#include "Markdown/MarkdownTree.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <functional>
#include <tuple>

#include <Windows.h>
#include <wil/result.h>

extern "C"
{
#include <entity.h>
}

#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

using Kind = MarkdownBlock::Kind;

// Deeper lists and quotes are shown on the last level. Otherwise a few characters could exhaust the stack.
constexpr size_t MostLevels = 16;
constexpr std::wstring_view UnknownCharacter = L"\uFFFD";

std::wstring ToText(std::string_view text)
{
    return slipway::FromUtf8(text).value();
}

void AppendCharacter(std::wstring& text, unsigned codePoint)
{
    constexpr unsigned FirstBehindPlane = 0x10000;
    const bool isValid =
        codePoint != 0 && codePoint <= 0x10FFFF && (codePoint < 0xD800 || codePoint > 0xDFFF);
    if (!isValid)
    {
        text += UnknownCharacter;
    }
    else if (codePoint < FirstBehindPlane)
    {
        text += static_cast<wchar_t>(codePoint);
    }
    else
    {
        text += static_cast<wchar_t>(0xD800 + ((codePoint - FirstBehindPlane) >> 10));
        text += static_cast<wchar_t>(0xDC00 + ((codePoint - FirstBehindPlane) & 0x3FF));
    }
}

// entity is something like &amp; or &#x41;.
std::wstring ReadEntity(std::string_view entity)
{
    std::wstring text;
    if (entity.starts_with("&#"))
    {
        const bool isHexadecimal = entity.size() > 2 && (entity[2] == 'x' || entity[2] == 'X');
        const std::string_view digits = entity.substr(isHexadecimal ? 3 : 2);
        unsigned codePoint = 0;
        const auto read =
            std::from_chars(digits.data(), digits.data() + digits.size(), codePoint, isHexadecimal ? 16 : 10);
        AppendCharacter(text, read.ec == std::errc{} ? codePoint : 0);
        return text;
    }
    const ENTITY* known = entity_lookup(entity.data(), entity.size());
    if (!known)
    {
        return ToText(entity);
    }
    for (const unsigned codePoint : known->codepoints)
    {
        if (codePoint != 0)
        {
            AppendCharacter(text, codePoint);
        }
    }
    return text;
}

std::wstring ReadPiece(MD_TEXTTYPE type, std::string_view text)
{
    switch (type)
    {
    case MD_TEXT_NULLCHAR:
        return std::wstring{UnknownCharacter};
    case MD_TEXT_ENTITY:
        return ReadEntity(text);
    case MD_TEXT_SOFTBR:
        return L" ";
    default:
        return ToText(text);
    }
}

std::wstring ReadAttribute(const MD_ATTRIBUTE& attribute)
{
    std::wstring text;
    for (size_t piece = 0; attribute.size > 0 && attribute.substr_offsets[piece] < attribute.size; ++piece)
    {
        const MD_OFFSET start = attribute.substr_offsets[piece];
        text += ReadPiece(attribute.substr_types[piece],
                          {attribute.text + start, attribute.substr_offsets[piece + 1] - start});
    }
    return text;
}

template <typename Detail> const Detail& As(const void* detail)
{
    return *static_cast<const Detail*>(detail);
}

template <size_t Count> bool IsOneOf(std::string_view name, const std::array<std::string_view, Count>& names)
{
    return std::ranges::find(names, name) != names.end();
}

// These begin a new line.
bool IsContainer(std::string_view name)
{
    static constexpr std::array<std::string_view, 30> Names{
        "div",    "p",    "center",     "h1",      "h2",      "h3",      "h4",     "h5", "h6",      "ul",
        "ol",     "li",   "blockquote", "details", "table",   "thead",   "tbody",  "tr", "section", "header",
        "footer", "main", "nav",        "article", "summary", "caption", "figure", "dl", "dt",      "dd"};
    return IsOneOf(name, Names);
}

// These change how the text in them looks.
bool IsFormat(std::string_view name)
{
    static constexpr std::array<std::string_view, 12> Names{"a", "b",      "strong", "i",   "em",   "del",
                                                            "s", "strike", "code",   "kbd", "samp", "tt"};
    return IsOneOf(name, Names);
}

// These say nothing that a preview could show.
bool IsLeftOut(std::string_view name)
{
    static constexpr std::array<std::string_view, 17> Names{
        "picture", "source", "span", "font", "sub",      "sup", "u",   "small",     "mark",
        "ins",     "abbr",   "td",   "th",   "colgroup", "col", "wbr", "figcaption"};
    return IsOneOf(name, Names) || name == "script" || name == "style";
}

bool IsLevel(MD_BLOCKTYPE type)
{
    return type == MD_BLOCK_QUOTE || type == MD_BLOCK_UL || type == MD_BLOCK_OL || type == MD_BLOCK_LI;
}

MarkdownBlock::Side SideOf(MD_ALIGN align)
{
    return align == MD_ALIGN_CENTER  ? MarkdownBlock::Side::Center
           : align == MD_ALIGN_RIGHT ? MarkdownBlock::Side::Right
                                     : MarkdownBlock::Side::Left;
}

std::optional<MarkdownBlock::Side> SideOf(const HtmlPiece& tag)
{
    const std::string_view align = tag.Attribute("align");
    if (tag.name == "center" || align == "center" || align == "middle")
    {
        return MarkdownBlock::Side::Center;
    }
    return align == "right"  ? std::optional{MarkdownBlock::Side::Right}
           : align == "left" ? std::optional{MarkdownBlock::Side::Left}
                             : std::nullopt;
}

bool IsSameFormat(const MarkdownSpan& first, const MarkdownSpan& second)
{
    const auto format = [](const MarkdownSpan& span) {
        return std::tie(span.kind, span.isBold, span.isItalic, span.isStruckOut, span.link);
    };
    return first.kind != MarkdownSpan::Kind::Picture && format(first) == format(second);
}

// Replaces entities, and turns several spaces and line breaks into one space, as HTML demands.
std::wstring ReadHtmlText(std::string_view text)
{
    constexpr size_t LongestEntity = 40;
    std::wstring result;
    while (!text.empty())
    {
        const size_t spaces = std::min(text.find_first_not_of(" \t\r\n\f"), text.size());
        if (spaces > 0)
        {
            result += L' ';
            text.remove_prefix(spaces);
            continue;
        }
        size_t length = std::min(text.find_first_of(" \t\r\n\f&", 1), text.size());
        const size_t end = text.front() == '&' ? text.substr(0, LongestEntity).find(';') : text.npos;
        if (end != text.npos && end <= length)
        {
            length = end + 1;
            result += ReadEntity(text.substr(0, length));
        }
        else
        {
            result += ToText(text.substr(0, length));
        }
        text.remove_prefix(length);
    }
    return result;
}

// Something like 112 or 112px. A share of the page is no width.
std::optional<unsigned> ReadWidth(std::string_view text)
{
    unsigned width = 0;
    const char* const end = text.data() + text.size();
    const auto read = std::from_chars(text.data(), end, width);
    const std::string_view unit{read.ptr, end};
    return read.ec == std::errc{} && width > 0 && (unit.empty() || unit == "px") ? std::optional{width}
                                                                                 : std::nullopt;
}

std::optional<MarkdownBlock::Notice> ReadNotice(std::wstring_view text)
{
    using enum MarkdownBlock::Notice;
    constexpr std::array<std::pair<std::wstring_view, MarkdownBlock::Notice>, 5> Notices{
        {{L"[!NOTE]", Note},
         {L"[!TIP]", Tip},
         {L"[!IMPORTANT]", Important},
         {L"[!WARNING]", Warning},
         {L"[!CAUTION]", Caution}}};
    const auto found = std::ranges::find_if(Notices, [text](const auto& notice) {
        return CompareStringOrdinal(notice.first.data(), static_cast<int>(notice.first.size()), text.data(),
                                    static_cast<int>(text.size()), TRUE) == CSTR_EQUAL;
    });
    return found == Notices.end() ? std::nullopt : std::optional{found->second};
}

} // namespace

MarkdownTree::MarkdownTree(std::string_view source) : m_source{source}
{
    m_open.push_back({&m_root});
}

std::vector<MarkdownBlock> MarkdownTree::Take()
{
    return std::move(m_root.children);
}

void MarkdownTree::Enter(MD_BLOCKTYPE type, const void* detail)
{
    if (IsLevel(type) && (m_skippedLevels > 0 || m_open.size() > MostLevels))
    {
        ++m_skippedLevels;
        return;
    }
    switch (type)
    {
    case MD_BLOCK_QUOTE:
        Open({.kind = Kind::Quote});
        break;
    case MD_BLOCK_UL:
        Open({.kind = Kind::List});
        break;
    case MD_BLOCK_OL:
        Open({.kind = Kind::List, .firstNumber = As<MD_BLOCK_OL_DETAIL>(detail).start});
        break;
    case MD_BLOCK_LI: {
        const auto& item = As<MD_BLOCK_LI_DETAIL>(detail);
        Open({.kind = Kind::Item});
        if (item.is_task)
        {
            MarkdownBlock& task = *m_open.back().block;
            task.isDone = item.task_mark != ' ';
            task.taskNumber = m_tasks++;
            task.taskMark = item.task_mark_offset;
        }
        break;
    }
    case MD_BLOCK_HR:
        Open({.kind = Kind::Rule});
        break;
    case MD_BLOCK_H:
        Open({.kind = Kind::Heading, .level = As<MD_BLOCK_H_DETAIL>(detail).level});
        break;
    case MD_BLOCK_CODE:
        Open({.kind = Kind::Code, .language = ReadAttribute(As<MD_BLOCK_CODE_DETAIL>(detail).lang)});
        break;
    case MD_BLOCK_P:
        Open({.kind = Kind::Paragraph});
        break;
    case MD_BLOCK_TABLE:
        Open({.kind = Kind::Table});
        break;
    case MD_BLOCK_TR:
        Open({.kind = Kind::Row});
        break;
    case MD_BLOCK_TH:
    case MD_BLOCK_TD:
        Open({.kind = Kind::Cell,
              .side = SideOf(As<MD_BLOCK_TD_DETAIL>(detail).align),
              .isInHeader = type == MD_BLOCK_TH});
        break;
    case MD_BLOCK_HTML:
        CloseLooseText();
        m_isHtmlBlock = true;
        break;
    default:
        // The document itself, and the two parts of a table.
        break;
    }
}

void MarkdownTree::Leave(MD_BLOCKTYPE type)
{
    FinishHtml();
    m_formats.clear();
    if (IsLevel(type) && m_skippedLevels > 0)
    {
        --m_skippedLevels;
        return;
    }
    if (type == MD_BLOCK_HTML)
    {
        CloseLooseText();
        m_isHtmlBlock = false;
        m_needsBullet = false;
        return;
    }
    if (type == MD_BLOCK_DOC || type == MD_BLOCK_THEAD || type == MD_BLOCK_TBODY)
    {
        return;
    }
    CloseLooseText();
    const bool isOnlyNotice = type == MD_BLOCK_P && TakeNotice();
    if (type == MD_BLOCK_H)
    {
        TakeTask();
    }
    // What HTML has opened in a list or quote ends with it.
    m_containers.erase(m_containers.begin() + std::min(m_open.back().containers, m_containers.size()),
                       m_containers.end());
    m_open.pop_back();
    if (isOnlyNotice)
    {
        m_open.back().block->children.pop_back();
    }
}

void MarkdownTree::Enter(MD_SPANTYPE type, const void* detail)
{
    FinishHtml();
    switch (type)
    {
    case MD_SPAN_EM:
        ++m_italic;
        break;
    case MD_SPAN_STRONG:
        ++m_bold;
        break;
    case MD_SPAN_DEL:
        ++m_struckOut;
        break;
    case MD_SPAN_CODE:
        m_isCode = true;
        break;
    case MD_SPAN_A:
        m_link = ReadAttribute(As<MD_SPAN_A_DETAIL>(detail).href);
        break;
    case MD_SPAN_IMG:
        // The description of a picture can contain another one.
        if (m_pictures++ == 0)
        {
            MarkdownSpan picture = Format(MarkdownSpan::Kind::Picture);
            picture.source = ReadAttribute(As<MD_SPAN_IMG_DETAIL>(detail).src);
            TextBlock().spans.push_back(std::move(picture));
        }
        break;
    default:
        break;
    }
}

void MarkdownTree::Leave(MD_SPANTYPE type)
{
    FinishHtml();
    switch (type)
    {
    case MD_SPAN_EM:
        --m_italic;
        break;
    case MD_SPAN_STRONG:
        --m_bold;
        break;
    case MD_SPAN_DEL:
        --m_struckOut;
        break;
    case MD_SPAN_CODE:
        m_isCode = false;
        break;
    case MD_SPAN_A:
        m_link.clear();
        break;
    case MD_SPAN_IMG:
        --m_pictures;
        break;
    default:
        break;
    }
}

void MarkdownTree::Add(MD_TEXTTYPE type, std::string_view text)
{
    if (type == MD_TEXT_HTML)
    {
        if (m_html.empty())
        {
            m_htmlStart = text;
        }
        m_html += text;
        return;
    }
    FinishHtml();
    if ((type == MD_TEXT_SOFTBR || type == MD_TEXT_BR) && TakeNotice())
    {
        return;
    }
    MarkdownBlock& block = TextBlock();
    RememberPosition(text);
    if (block.kind == Kind::Code)
    {
        block.code += type == MD_TEXT_NULLCHAR ? slipway::ToUtf8(UnknownCharacter) : std::string{text};
        return;
    }
    if (m_pictures > 0)
    {
        block.spans.back().text += type == MD_TEXT_BR ? L" " : ReadPiece(type, text);
        return;
    }
    if (type == MD_TEXT_BR)
    {
        block.spans.push_back({.kind = MarkdownSpan::Kind::LineBreak});
        return;
    }
    AddText(block, m_isCode ? MarkdownSpan::Kind::Code : MarkdownSpan::Kind::Text, ReadPiece(type, text));
}

void MarkdownTree::AddText(MarkdownBlock& block, MarkdownSpan::Kind kind, std::wstring text) const
{
    MarkdownSpan span = Format(kind);
    if (!block.spans.empty() && IsSameFormat(block.spans.back(), span))
    {
        block.spans.back().text += text;
        return;
    }
    span.text = std::move(text);
    block.spans.push_back(std::move(span));
}

bool MarkdownTree::HasFormat(std::string_view first, std::string_view second) const
{
    return std::ranges::any_of(
        m_formats, [&](const HtmlFormat& format) { return format.name == first || format.name == second; });
}

MarkdownSpan MarkdownTree::Format(MarkdownSpan::Kind kind) const
{
    const bool isCode = HasFormat("code", "kbd") || HasFormat("samp", "tt");
    const bool isSummary = m_isHtmlBlock && std::ranges::find(m_containers, "summary",
                                                              &HtmlContainer::name) != m_containers.end();
    const auto link = std::ranges::find_if(m_formats.rbegin(), m_formats.rend(),
                                           [](const HtmlFormat& format) { return !format.link.empty(); });
    return {.kind = isCode && kind == MarkdownSpan::Kind::Text ? MarkdownSpan::Kind::Code : kind,
            .isBold = m_bold > 0 || isSummary || HasFormat("b", "strong"),
            .isItalic = m_italic > 0 || HasFormat("i", "em"),
            .isStruckOut = m_struckOut > 0 || HasFormat("del", "s") || HasFormat("strike", "strike"),
            .link = m_link.empty() && link != m_formats.rend() ? link->link : m_link};
}

void MarkdownTree::Open(MarkdownBlock block)
{
    CloseLooseText();
    if (block.kind == Kind::Paragraph || block.kind == Kind::Heading || block.kind == Kind::Table)
    {
        const auto container =
            std::ranges::find_if(m_containers.rbegin(), m_containers.rend(),
                                 [](const HtmlContainer& candidate) { return candidate.side.has_value(); });
        block.side = container == m_containers.rend() ? MarkdownBlock::Side::Left : *container->side;
    }
    if (m_open.size() == 1)
    {
        m_tasks = 0;
    }
    // The blocks above do not change as long as this one is open, so the address stays valid.
    m_open.push_back({&m_open.back().block->children.emplace_back(std::move(block)), m_containers.size()});
}

// The short form of a list has no paragraphs. The text gets one, so that it looks the same everywhere.
MarkdownBlock& MarkdownTree::TextBlock()
{
    const Kind kind = m_open.back().block->kind;
    if (m_open.size() == 1 || kind == Kind::Quote || kind == Kind::List || kind == Kind::Item)
    {
        const unsigned heading = HtmlHeading();
        Open({.kind = heading > 0 ? Kind::Heading : Kind::Paragraph, .level = heading});
        m_hasLooseText = true;
        if (std::exchange(m_needsBullet, false))
        {
            m_open.back().block->spans.push_back({.text = L"\u2022 "});
        }
    }
    return *m_open.back().block;
}

void MarkdownTree::CloseLooseText()
{
    if (m_hasLooseText)
    {
        m_hasLooseText = false;
        // From the line breaks between tags.
        std::vector<MarkdownSpan>& spans = m_open.back().block->spans;
        if (m_isHtmlBlock && !spans.empty() && spans.back().text.ends_with(L' '))
        {
            spans.back().text.pop_back();
            if (spans.back().text.empty() && spans.back().kind == MarkdownSpan::Kind::Text)
            {
                spans.pop_back();
            }
        }
        m_open.pop_back();
    }
}

bool MarkdownTree::TakeNotice()
{
    if (m_open.size() < 2 || m_open.back().block->kind != Kind::Paragraph)
    {
        return false;
    }
    MarkdownBlock& text = *m_open.back().block;
    MarkdownBlock& quote = *m_open[m_open.size() - 2].block;
    if (quote.kind != Kind::Quote || quote.children.size() != 1 || text.spans.size() != 1 ||
        text.spans.front() != MarkdownSpan{.text = text.spans.front().text} || quote.notice)
    {
        return false;
    }
    quote.notice = ReadNotice(text.spans.front().text);
    if (quote.notice)
    {
        text.spans.clear();
    }
    return quote.notice.has_value();
}

void MarkdownTree::TakeTask()
{
    constexpr size_t MarkLength = 3;
    MarkdownBlock& heading = *m_open.back().block;
    if (heading.spans.empty() || heading.spans.front().kind != MarkdownSpan::Kind::Text || !heading.position)
    {
        return;
    }
    // The source tells whether the text was meant like that, and not escaped or made of entities.
    const size_t start = *heading.position;
    const std::string_view mark = m_source.substr(start, MarkLength);
    const bool isDone = mark == "[x]" || mark == "[X]";
    std::wstring& text = heading.spans.front().text;
    if ((!isDone && mark != "[ ]") || (start > 0 && m_source[start - 1] == '\\') ||
        text.size() <= MarkLength + 1 || !text.starts_with(ToText(mark)) || text[MarkLength] != L' ')
    {
        return;
    }
    text.erase(0, std::min(text.find_first_not_of(L' ', MarkLength), text.size()));
    heading.isDone = isDone;
    heading.taskNumber = m_tasks++;
    heading.taskMark = start + 1;
}

void MarkdownTree::RememberPosition(std::string_view text)
{
    // md4c takes line breaks and a few other characters from elsewhere.
    const std::less_equal<> isNotBehind;
    if (!isNotBehind(m_source.data(), text.data()) ||
        !isNotBehind(text.data() + text.size(), m_source.data() + m_source.size()))
    {
        return;
    }
    const auto position = static_cast<size_t>(text.data() - m_source.data());
    for (const Level& level : m_open)
    {
        level.block->position = level.block->position.value_or(position);
    }
}

void MarkdownTree::FinishHtml()
{
    if (m_html.empty())
    {
        return;
    }
    const std::string html = std::exchange(m_html, {});
    if (m_pictures > 0)
    {
        // A picture is described without formats.
        return;
    }
    for (const HtmlPiece& piece : ReadHtml(html))
    {
        switch (piece.kind)
        {
        case HtmlPiece::Kind::Text:
            AddHtmlText(piece.source);
            break;
        case HtmlPiece::Kind::StartTag:
            StartTag(piece);
            break;
        case HtmlPiece::Kind::EndTag:
            EndTag(piece);
            break;
        }
    }
}

void MarkdownTree::StartTag(const HtmlPiece& tag)
{
    if (tag.name == "img")
    {
        AddHtmlPicture(tag);
    }
    else if (tag.name == "br")
    {
        TextBlock().spans.push_back({.kind = MarkdownSpan::Kind::LineBreak});
    }
    else if (IsFormat(tag.name))
    {
        m_formats.push_back(
            {tag.name, tag.name == "a" ? ReadHtmlText(tag.Attribute("href")) : std::wstring{}});
    }
    else if (IsContainer(tag.name) || tag.name == "hr")
    {
        // Within a paragraph of Markdown it changes nothing.
        if (m_isHtmlBlock)
        {
            StartContainer(tag);
        }
    }
    else if (tag.name == "td" || tag.name == "th")
    {
        // Tables are not built. Their cells stand next to each other.
        AddHtmlText(" ");
    }
    else if (!IsLeftOut(tag.name))
    {
        AddHtmlText(tag.source);
    }
}

void MarkdownTree::EndTag(const HtmlPiece& tag)
{
    if (IsFormat(tag.name))
    {
        const auto format =
            std::ranges::find(m_formats.rbegin(), m_formats.rend(), tag.name, &HtmlFormat::name);
        if (format != m_formats.rend())
        {
            m_formats.erase(std::next(format).base());
        }
    }
    else if (IsContainer(tag.name))
    {
        if (m_isHtmlBlock)
        {
            EndContainer(tag.name);
        }
    }
    else if (tag.name != "br" && tag.name != "hr" && tag.name != "img" && !IsLeftOut(tag.name))
    {
        AddHtmlText(tag.source);
    }
}

void MarkdownTree::StartContainer(const HtmlPiece& tag)
{
    CloseLooseText();
    if (tag.name == "hr")
    {
        Open({.kind = Kind::Rule});
        m_open.pop_back();
        return;
    }
    // The end of these is often left out.
    constexpr std::array<std::string_view, 5> EndingThemselves{"p", "li", "tr", "dt", "dd"};
    if (!m_containers.empty() && m_containers.back().name == tag.name && IsOneOf(tag.name, EndingThemselves))
    {
        m_containers.pop_back();
    }
    m_containers.push_back({tag.name, SideOf(tag)});
    m_needsBullet = tag.name == "li";
}

void MarkdownTree::EndContainer(const std::string& name)
{
    CloseLooseText();
    m_needsBullet = false;
    const auto container =
        std::ranges::find(m_containers.rbegin(), m_containers.rend(), name, &HtmlContainer::name);
    if (container != m_containers.rend())
    {
        m_containers.erase(std::next(container).base(), m_containers.end());
    }
}

void MarkdownTree::AddHtmlText(std::string_view text)
{
    std::wstring shown = ReadHtmlText(text);
    const Kind kind = m_open.back().block->kind;
    const std::vector<MarkdownSpan>& spans = m_open.back().block->spans;
    const bool isInText =
        m_hasLooseText || kind == Kind::Paragraph || kind == Kind::Heading || kind == Kind::Cell;
    const bool needsNoSpace = !isInText || spans.empty() ||
                              spans.back().kind == MarkdownSpan::Kind::LineBreak ||
                              spans.back().text.ends_with(L' ');
    if (needsNoSpace && shown.starts_with(L' '))
    {
        shown.erase(0, 1);
    }
    if (shown.empty())
    {
        return;
    }
    MarkdownBlock& block = TextBlock();
    RememberPosition(m_htmlStart);
    AddText(block, MarkdownSpan::Kind::Text, std::move(shown));
}

void MarkdownTree::AddHtmlPicture(const HtmlPiece& tag)
{
    MarkdownSpan picture = Format(MarkdownSpan::Kind::Picture);
    picture.text = ReadHtmlText(tag.Attribute("alt"));
    picture.source = ReadHtmlText(tag.Attribute("src"));
    picture.width = ReadWidth(tag.Attribute("width"));
    MarkdownBlock& block = TextBlock();
    RememberPosition(m_htmlStart);
    block.spans.push_back(std::move(picture));
}

unsigned MarkdownTree::HtmlHeading() const
{
    if (m_isHtmlBlock)
    {
        for (const HtmlContainer& container : m_containers)
        {
            if (container.name.size() == 2 && container.name[0] == 'h')
            {
                return static_cast<unsigned>(container.name[1] - '0');
            }
        }
    }
    return 0;
}

} // namespace tystie
