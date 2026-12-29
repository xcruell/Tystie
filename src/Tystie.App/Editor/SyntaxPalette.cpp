#include "pch.h"
#include "Editor/SyntaxPalette.h"

namespace tystie
{

namespace
{

using winrt::Windows::UI::ViewManagement::UIElementType;

slipway::ColorValue Faded(slipway::ColorValue color)
{
    constexpr double Share = 0.45;
    color.alpha = static_cast<uint8_t>(color.alpha * Share);
    return color;
}

SyntaxPalette ReadContrastColors()
{
    const winrt::Windows::UI::ViewManagement::UISettings settings;
    const auto read = [&settings](UIElementType element) {
        const winrt::Windows::UI::Color color = settings.UIElementColor(element);
        return slipway::ColorValue{color.A, color.R, color.G, color.B};
    };
    const slipway::ColorValue background = read(UIElementType::Window);
    const slipway::ColorValue text = read(UIElementType::WindowText);
    return {.background = background,
            .text = text,
            .lineNumbers = text,
            .marks = text,
            .currentLine = background,
            .selection = read(UIElementType::Highlight),
            .caret = text,
            .error = text,
            .link = read(UIElementType::Hotlight)};
}

} // namespace

SyntaxPalette ReadSyntaxPalette(const slipway::ThemeService& themes, bool isDark,
                                const std::filesystem::path& syntaxColors)
{
    if (winrt::Windows::UI::ViewManagement::AccessibilitySettings{}.HighContrast())
    {
        return ReadContrastColors();
    }
    const slipway::ColorPalette& colors = isDark ? themes.Style().dark : themes.Style().light;
    const slipway::ColorValue background = slipway::Blend(colors.surface, colors.windowBackground);
    SyntaxPalette palette{.background = background,
                          .text = slipway::Blend(colors.textPrimary, background),
                          .lineNumbers = slipway::Blend(colors.textSecondary, background),
                          .marks = slipway::Blend(Faded(colors.textSecondary), background),
                          .currentLine = slipway::Blend(colors.surfaceHover, background),
                          .selection = slipway::Blend(colors.selection, background),
                          .caret = slipway::Blend(colors.accent, background),
                          .syntax = LoadSyntaxColors(syntaxColors, themes.Style().id, isDark)};
    // The user can choose any background.
    const slipway::ColorValue backgrounds[]{background, palette.currentLine, palette.selection};
    for (auto& [role, color] : palette.syntax)
    {
        color = MakeReadable(color, palette.text, backgrounds);
    }
    palette.link = MakeReadable(palette.caret, palette.text, backgrounds);
    palette.error = palette.syntax.at(SyntaxRole::Error);
    return palette;
}

winrt::Microsoft::UI::Xaml::Media::SolidColorBrush CreateBrush(slipway::ColorValue color)
{
    return winrt::Microsoft::UI::Xaml::Media::SolidColorBrush{
        {color.alpha, color.red, color.green, color.blue}};
}

} // namespace tystie
