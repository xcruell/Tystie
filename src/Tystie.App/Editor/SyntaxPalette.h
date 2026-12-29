#pragma once

#include "Languages/SyntaxColors.h"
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
    // Dots for spaces, and lines for the indentation. Visible, but far behind the text.
    slipway::ColorValue marks;
    slipway::ColorValue currentLine;
    slipway::ColorValue selection;
    slipway::ColorValue caret;
    slipway::ColorValue error;
    slipway::ColorValue link;
    // Whatever is missing has the color of the text.
    SyntaxColors syntax;
};

// Those of the color style that is active now. syntaxColors is the folder with the colors of all styles. The
// contrast mode of Windows takes precedence.
[[nodiscard]] SyntaxPalette ReadSyntaxPalette(const slipway::ThemeService& themes, bool isDark,
                                              const std::filesystem::path& syntaxColors);

[[nodiscard]] winrt::Microsoft::UI::Xaml::Media::SolidColorBrush CreateBrush(slipway::ColorValue color);

} // namespace tystie
