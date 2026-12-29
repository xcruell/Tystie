#include "Markdown/HtmlPieces.h"

#include <algorithm>
#include <array>

namespace tystie
{

namespace
{

// Longer ones are text. Otherwise many tags that never end would take minutes.
constexpr size_t LongestTag = 16 * 1024;
constexpr std::string_view Spaces = " \t\r\n\f";

bool IsLetter(char character)
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

std::string ToLowerAscii(std::string_view text)
{
    std::string lower{text};
    std::ranges::transform(lower, lower.begin(), [](char character) {
        return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
    });
    return lower;
}

// The length of a comment or declaration at the beginning of html. 0 if there is none.
size_t LengthOfHidden(std::string_view html)
{
    constexpr std::array<std::pair<std::string_view, std::string_view>, 4> Hidden{
        {{"<!--", "-->"}, {"<![CDATA[", "]]>"}, {"<!", ">"}, {"<?", "?>"}}};
    for (const auto& [start, end] : Hidden)
    {
        if (html.starts_with(start))
        {
            const size_t found = html.find(end, start.size());
            return found == html.npos ? html.size() : found + end.size();
        }
    }
    return 0;
}

// Reads what stands behind the name, and returns the position behind the tag. npos if it never ends.
size_t ReadAttributes(std::string_view html, size_t position, HtmlPiece& tag)
{
    while (true)
    {
        position = html.find_first_not_of(" \t\r\n\f/", position);
        if (position == html.npos)
        {
            return html.npos;
        }
        if (html[position] == '>')
        {
            return position + 1;
        }
        // A name has at least one character, so that every round gets further.
        const size_t nameEnd = html.find_first_of(" \t\r\n\f/>=", position + 1);
        if (nameEnd == html.npos)
        {
            return html.npos;
        }
        const std::string_view name = html.substr(position, nameEnd - position);
        std::string_view value;
        position = html.find_first_not_of(Spaces, nameEnd);
        if (position != html.npos && html[position] == '=')
        {
            position = html.find_first_not_of(Spaces, position + 1);
            if (position == html.npos)
            {
                return html.npos;
            }
            const char quote = html[position];
            const bool isQuoted = quote == '"' || quote == '\'';
            position += isQuoted ? 1 : 0;
            const size_t end =
                isQuoted ? html.find(quote, position) : html.find_first_of(" \t\r\n\f>", position);
            if (end == html.npos)
            {
                return html.npos;
            }
            value = html.substr(position, end - position);
            position = end + (isQuoted ? 1 : 0);
        }
        tag.attributes.emplace_back(ToLowerAscii(name), value);
    }
}

// Empty if there is no complete tag at the beginning of html.
std::optional<HtmlPiece> ReadTag(std::string_view html)
{
    const bool isEnd = html.starts_with("</");
    const size_t start = isEnd ? 2 : 1;
    if (html.size() <= start || !IsLetter(html[start]))
    {
        return std::nullopt;
    }
    const size_t nameEnd = html.find_first_of(" \t\r\n\f/>", start);
    if (nameEnd == html.npos)
    {
        return std::nullopt;
    }
    HtmlPiece tag{.kind = isEnd ? HtmlPiece::Kind::EndTag : HtmlPiece::Kind::StartTag,
                  .name = ToLowerAscii(html.substr(start, nameEnd - start))};
    const size_t end = ReadAttributes(html, nameEnd, tag);
    if (end == html.npos)
    {
        return std::nullopt;
    }
    tag.source = html.substr(0, end);
    return tag;
}

// Where the content of a script or style ends.
size_t FindEndTag(std::string_view html, std::string_view name)
{
    for (size_t position = html.find("</"); position != html.npos; position = html.find("</", position + 2))
    {
        if (ToLowerAscii(html.substr(position + 2, name.size())) == name)
        {
            return position;
        }
    }
    return html.size();
}

} // namespace

std::string_view HtmlPiece::Attribute(std::string_view attribute) const
{
    const auto found = std::ranges::find(attributes, attribute, &decltype(attributes)::value_type::first);
    return found == attributes.end() ? std::string_view{} : found->second;
}

std::vector<HtmlPiece> ReadHtml(std::string_view html)
{
    std::vector<HtmlPiece> pieces;
    size_t textStart = 0;
    size_t position = 0;
    const auto finishText = [&] {
        if (position > textStart)
        {
            pieces.push_back({.source = html.substr(textStart, position - textStart)});
        }
    };
    while ((position = html.find('<', position)) != html.npos)
    {
        const std::string_view rest = html.substr(position);
        if (const size_t hidden = LengthOfHidden(rest); hidden > 0)
        {
            finishText();
            textStart = position += hidden;
            continue;
        }
        std::optional<HtmlPiece> tag = ReadTag(rest.substr(0, LongestTag));
        if (!tag)
        {
            ++position;
            continue;
        }
        finishText();
        position += tag->source.size();
        if (tag->kind == HtmlPiece::Kind::StartTag && (tag->name == "script" || tag->name == "style"))
        {
            position += FindEndTag(html.substr(position), tag->name);
        }
        textStart = position;
        pieces.push_back(std::move(*tag));
    }
    position = html.size();
    finishText();
    return pieces;
}

} // namespace tystie
