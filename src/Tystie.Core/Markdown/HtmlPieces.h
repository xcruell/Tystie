#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace tystie
{

// A tag, or the text between two of them.
struct HtmlPiece
{
    enum class Kind
    {
        Text,
        StartTag,
        EndTag,
    };

    // Empty if the tag does not have it.
    [[nodiscard]] std::string_view Attribute(std::string_view attribute) const;

    Kind kind{};
    // As it is written.
    std::string_view source;
    // Of a tag, in lower case.
    std::string name;
    // Names in lower case, and values without quotation marks.
    std::vector<std::pair<std::string, std::string_view>> attributes;
};

// Never fails: what is no tag is text. Leaves out comments, scripts and styles. The pieces refer to html.
[[nodiscard]] std::vector<HtmlPiece> ReadHtml(std::string_view html);

} // namespace tystie
