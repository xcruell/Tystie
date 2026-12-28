#include "Markdown/MarkdownDocument.h"

#include <algorithm>
#include <charconv>
#include <exception>
#include <functional>
#include <tuple>

#include <Windows.h>
#include <wil/result.h>

extern "C"
{
#include <entity.h>
}
#include <md4c.h>

#include "Languages/Words.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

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

// Turns what md4c reports into a tree.
class TreeBuilder
{
public:
    explicit TreeBuilder(std::string_view source) : m_source{source}
    {
        m_open.push_back(&m_root);
    }
    TreeBuilder(const TreeBuilder&) = delete;
    TreeBuilder& operator=(const TreeBuilder&) = delete;

    std::vector<MarkdownBlock> Take()
    {
        return std::move(m_root.children);
    }

    void Enter(MD_BLOCKTYPE type, const void* detail)
    {
        using Kind = MarkdownBlock::Kind;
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
            Open({.kind = Kind::Item,
                  .isDone = item.is_task ? std::optional{item.task_mark != ' '} : std::nullopt});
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
        default:
            // The document itself, and the two parts of a table.
            break;
        }
    }

    void Leave(MD_BLOCKTYPE type)
    {
        if (IsLevel(type) && m_skippedLevels > 0)
        {
            --m_skippedLevels;
            return;
        }
        if (type != MD_BLOCK_DOC && type != MD_BLOCK_THEAD && type != MD_BLOCK_TBODY)
        {
            CloseLooseText();
            m_open.pop_back();
        }
    }

    void Enter(MD_SPANTYPE type, const void* detail)
    {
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

    void Leave(MD_SPANTYPE type)
    {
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

    void Add(MD_TEXTTYPE type, std::string_view text)
    {
        MarkdownBlock& block = TextBlock();
        RememberPosition(text);
        if (block.kind == MarkdownBlock::Kind::Code)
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
        MarkdownSpan span = Format(m_isCode ? MarkdownSpan::Kind::Code : MarkdownSpan::Kind::Text);
        if (!block.spans.empty() && IsSameFormat(block.spans.back(), span))
        {
            block.spans.back().text += ReadPiece(type, text);
            return;
        }
        span.text = ReadPiece(type, text);
        block.spans.push_back(std::move(span));
    }

private:
    template <typename Detail> static const Detail& As(const void* detail)
    {
        return *static_cast<const Detail*>(detail);
    }

    static bool IsLevel(MD_BLOCKTYPE type)
    {
        return type == MD_BLOCK_QUOTE || type == MD_BLOCK_UL || type == MD_BLOCK_OL || type == MD_BLOCK_LI;
    }

    static MarkdownBlock::Side SideOf(MD_ALIGN align)
    {
        return align == MD_ALIGN_CENTER  ? MarkdownBlock::Side::Center
               : align == MD_ALIGN_RIGHT ? MarkdownBlock::Side::Right
                                         : MarkdownBlock::Side::Left;
    }

    static bool IsSameFormat(const MarkdownSpan& first, const MarkdownSpan& second)
    {
        const auto format = [](const MarkdownSpan& span) {
            return std::tie(span.kind, span.isBold, span.isItalic, span.isStruckOut, span.link);
        };
        return first.kind != MarkdownSpan::Kind::Picture && format(first) == format(second);
    }

    [[nodiscard]] MarkdownSpan Format(MarkdownSpan::Kind kind) const
    {
        return {.kind = kind,
                .isBold = m_bold > 0,
                .isItalic = m_italic > 0,
                .isStruckOut = m_struckOut > 0,
                .link = m_link};
    }

    void Open(MarkdownBlock block)
    {
        CloseLooseText();
        // The blocks above do not change as long as this one is open, so the address stays valid.
        m_open.push_back(&m_open.back()->children.emplace_back(std::move(block)));
    }

    // The short form of a list has no paragraphs. The text gets one, so that it looks the same everywhere.
    MarkdownBlock& TextBlock()
    {
        using enum MarkdownBlock::Kind;
        const MarkdownBlock::Kind kind = m_open.back()->kind;
        if (m_open.size() == 1 || kind == Quote || kind == List || kind == Item)
        {
            Open({.kind = Paragraph});
            m_hasLooseText = true;
        }
        return *m_open.back();
    }

    void CloseLooseText()
    {
        if (m_hasLooseText)
        {
            m_hasLooseText = false;
            m_open.pop_back();
        }
    }

    void RememberPosition(std::string_view text)
    {
        // md4c takes line breaks and a few other characters from elsewhere.
        const std::less_equal<> isNotBehind;
        if (!isNotBehind(m_source.data(), text.data()) ||
            !isNotBehind(text.data() + text.size(), m_source.data() + m_source.size()))
        {
            return;
        }
        const auto position = static_cast<size_t>(text.data() - m_source.data());
        for (MarkdownBlock* block : m_open)
        {
            block->position = block->position.value_or(position);
        }
    }

    std::string_view m_source;
    MarkdownBlock m_root;
    // From the outermost to the innermost.
    std::vector<MarkdownBlock*> m_open;
    size_t m_skippedLevels{};
    bool m_hasLooseText{};
    int m_bold{};
    int m_italic{};
    int m_struckOut{};
    int m_pictures{};
    bool m_isCode{};
    std::wstring m_link;
};

struct Parsing
{
    TreeBuilder tree;
    std::exception_ptr error;
};

// md4c is written in C, so no exception may pass through it.
template <typename Action> int Run(void* parsing, const Action& action) noexcept
{
    auto& current = *static_cast<Parsing*>(parsing);
    try
    {
        action(current.tree);
        return 0;
    }
    catch (...)
    {
        current.error = std::current_exception();
        return 1;
    }
}

} // namespace

bool MarkdownBlock::operator==(const MarkdownBlock& other) const
{
    const auto content = [](const MarkdownBlock& block) {
        return std::tie(block.kind, block.level, block.firstNumber, block.isDone, block.side,
                        block.isInHeader, block.language, block.code, block.spans, block.children);
    };
    return content(*this) == content(other);
}

std::vector<MarkdownBlock> ParseMarkdown(std::string_view text)
{
    THROW_HR_IF(E_INVALIDARG, text.size() > UINT_MAX);
    MD_PARSER parser{};
    parser.flags = MD_FLAG_PERMISSIVEAUTOLINKS | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS |
                   MD_FLAG_NOHTML;
    parser.enter_block = [](MD_BLOCKTYPE type, void* detail, void* parsing) {
        return Run(parsing, [&](TreeBuilder& tree) { tree.Enter(type, detail); });
    };
    parser.leave_block = [](MD_BLOCKTYPE type, void*, void* parsing) {
        return Run(parsing, [&](TreeBuilder& tree) { tree.Leave(type); });
    };
    parser.enter_span = [](MD_SPANTYPE type, void* detail, void* parsing) {
        return Run(parsing, [&](TreeBuilder& tree) { tree.Enter(type, detail); });
    };
    parser.leave_span = [](MD_SPANTYPE type, void*, void* parsing) {
        return Run(parsing, [&](TreeBuilder& tree) { tree.Leave(type); });
    };
    parser.text = [](MD_TEXTTYPE type, const MD_CHAR* piece, MD_SIZE size, void* parsing) {
        return Run(parsing, [&](TreeBuilder& tree) { tree.Add(type, {piece, size}); });
    };
    Parsing parsing{TreeBuilder{text}, nullptr};
    const int result = md_parse(text.data(), static_cast<MD_SIZE>(text.size()), &parser, &parsing);
    if (parsing.error)
    {
        std::rethrow_exception(parsing.error);
    }
    THROW_HR_IF(E_OUTOFMEMORY, result != 0);
    return parsing.tree.Take();
}

std::wstring AnchorOf(const MarkdownBlock& heading)
{
    std::wstring anchor;
    for (const MarkdownSpan& span : heading.spans)
    {
        for (const wchar_t character : span.text)
        {
            if (character == L' ')
            {
                anchor += L'-';
            }
            else if (character == L'-' || character == L'_' || IsCharAlphaNumericW(character))
            {
                anchor += character;
            }
        }
    }
    return ToLower(anchor);
}

} // namespace tystie
