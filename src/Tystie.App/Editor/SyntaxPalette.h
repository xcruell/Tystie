#pragma once

#include "Slipway.Core/Themes/ColorStyles.h"
#include "Slipway/Themes/ThemeService.h"

namespace tystie
{

// The colors of the editor, by their meaning.
struct SyntaxPalette
{
    // Never transparent: text has to stay readable in front of any background.
    slipway::ColorValue background;
    slipway::ColorValue text;
    slipway::ColorValue lineNumbers;
    slipway::ColorValue currentLine;
    slipway::ColorValue selection;
    slipway::ColorValue caret;
};

// Those of the color style that is active now. The contrast mode of Windows takes precedence.
[[nodiscard]] SyntaxPalette ReadSyntaxPalette(const slipway::ThemeService& themes, bool isDark);

} // namespace tystie
