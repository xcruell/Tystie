#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"

namespace tystie
{

// Creates the fields and buttons that finding in a text and in a folder have in common.
class SearchControls
{
public:
    using TextBox = winrt::Microsoft::UI::Xaml::Controls::TextBox;
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;
    using ToggleButton = winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton;
    using Panel = winrt::Microsoft::UI::Xaml::Controls::StackPanel;

    // context names the view in the log.
    SearchControls(const wchar_t* context, slipway::IconProvider& icons, slipway::ErrorReporter& errors);

    [[nodiscard]] static Panel CreateRow();
    [[nodiscard]] TextBox CreateField(const wchar_t* name, std::function<void(bool isShiftDown)> enter) const;
    [[nodiscard]] ToggleButton CreateOption(slipway::IconName icon, const wchar_t* name,
                                            std::function<void(bool isOn)> change) const;
    [[nodiscard]] ToggleButton CreateLetterOption(const wchar_t* letters, const wchar_t* name,
                                                  std::function<void(bool isOn)> change) const;
    [[nodiscard]] ToggleButton CreateCaseOption(std::function<void(bool isOn)> change) const;
    [[nodiscard]] ToggleButton CreateWordOption(std::function<void(bool isOn)> change) const;
    [[nodiscard]] ToggleButton CreatePatternOption(std::function<void(bool isOn)> change) const;
    [[nodiscard]] Button CreateIconButton(slipway::IconName icon, const wchar_t* name,
                                          std::function<void()> click) const;
    [[nodiscard]] Button CreateTextButton(const wchar_t* name, std::function<void()> click) const;
    [[nodiscard]] Button CreateCloseButton(std::function<void()> close) const;
    // Esc closes as well while the keyboard is anywhere in element.
    void CloseWithEscape(winrt::Microsoft::UI::Xaml::UIElement const& element,
                         std::function<void()> close) const;

private:
    [[nodiscard]] ToggleButton CreateToggle(winrt::Windows::Foundation::IInspectable const& glyph,
                                            const wchar_t* name, std::function<void(bool isOn)> change) const;
    void Connect(Button const& button, std::function<void()> click) const;

    const wchar_t* m_context;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
};

} // namespace tystie
