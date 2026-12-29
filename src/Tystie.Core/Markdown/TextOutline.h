#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace tystie
{

struct TextFont
{
    // In the order of preference, separated by commas as in CSS.
    std::wstring families;
    double size{};
    bool isBold{};
};

struct TextPlace
{
    double x{};
    // Of the line on which the letters stand.
    double y{};
    // How long the text has to be, instead of as long as it is.
    std::optional<double> length;
};

struct TextOutline
{
    // The data of an SVG path.
    std::string path;
    // Where more text would go on.
    double end{};
};

// Draws one line of text as a path. anchor is start, middle or end, and says what of the text is at its
// place.
[[nodiscard]] TextOutline OutlineText(const TextFont& font, std::wstring_view text, std::wstring_view anchor,
                                      const TextPlace& place);

} // namespace tystie
