#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "Search/SearchEngine.h"
#include "Slipway.Core/Themes/ColorStyles.h"

namespace tystie
{

struct ColorCode
{
    TextRange range;
    slipway::ColorValue color;

    [[nodiscard]] bool operator==(const ColorCode&) const = default;
};

// Finds #RGB, #RRGGBB, #RRGGBBAA, rgb(), rgba(), hsl() and hsla(), in their order. Only in one line each, and
// not as a part of a longer word.
[[nodiscard]] std::vector<ColorCode> FindColorCodes(std::string_view text);

// The same notation with another color, 0xRRGGBB. Spaces, capital letters and transparency stay as they are.
// #RGB becomes longer if it has to. code has to be one that was found.
[[nodiscard]] std::string ReplaceColor(std::string_view code, uint32_t color);

} // namespace tystie
