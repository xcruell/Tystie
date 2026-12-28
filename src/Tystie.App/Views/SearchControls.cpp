#include "pch.h"
#include "Views/SearchControls.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using slipway::ThemeResource;
using winrt::Windows::System::VirtualKey;
using ElementStyle = winrt::Microsoft::UI::Xaml::Style;

namespace
{

bool IsShiftDown()
{
    using winrt::Windows::UI::Core::CoreVirtualKeyStates;
    const auto state =
        winrt::Microsoft::UI::Input::InputKeyboardSource::GetKeyStateForCurrentThread(VirtualKey::Shift);
    return (state & CoreVirtualKeyStates::Down) == CoreVirtualKeyStates::Down;
}

Controls::TextBlock CreateLetters(const wchar_t* text)
{
    return slipway::CreateText(text, L"FindOptionTextStyle");
}

void Describe(UIElement const& element, const wchar_t* name)
{
    Automation::AutomationProperties::SetName(element, name);
    Controls::ToolTipService::SetToolTip(element, winrt::box_value(name));
}

} // namespace

SearchControls::SearchControls(const wchar_t* context, slipway::IconProvider& icons,
                               slipway::ErrorReporter& errors)
    : m_context{context}, m_icons{icons}, m_errors{errors}
{
}

SearchControls::Panel SearchControls::CreateRow()
{
    const Panel row;
    row.Style(ThemeResource<ElementStyle>(L"FindRowStyle"));
    return row;
}

SearchControls::TextBox SearchControls::CreateField(const wchar_t* name,
                                                    std::function<void(bool isShiftDown)> enter) const
{
    const TextBox field;
    field.Style(ThemeResource<ElementStyle>(L"FindFieldStyle"));
    field.PlaceholderText(name);
    Automation::AutomationProperties::SetName(field, name);
    field.PreviewKeyDown([&errors = m_errors, context = m_context,
                          enter = std::move(enter)](auto&&, Input::KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Enter)
        {
            args.Handled(true);
            errors.Guard(context, [&] { enter(IsShiftDown()); });
        }
    });
    return field;
}

SearchControls::ToggleButton SearchControls::CreateToggle(
    winrt::Windows::Foundation::IInspectable const& glyph, const wchar_t* name,
    std::function<void(bool isOn)> change) const
{
    const ToggleButton option;
    option.Style(ThemeResource<ElementStyle>(L"ToolbarToggleStyle"));
    option.Content(glyph);
    Describe(option, name);
    option.Click(
        [&errors = m_errors, context = m_context, change = std::move(change)](auto const& sender, auto&&) {
            errors.Guard(context, [&] { change(sender.template as<ToggleButton>().IsChecked().Value()); });
        });
    return option;
}

SearchControls::ToggleButton SearchControls::CreateOption(slipway::IconName icon, const wchar_t* name,
                                                          std::function<void(bool isOn)> change) const
{
    return CreateToggle(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"), name, std::move(change));
}

SearchControls::ToggleButton SearchControls::CreateLetterOption(const wchar_t* letters, const wchar_t* name,
                                                                std::function<void(bool isOn)> change) const
{
    return CreateToggle(CreateLetters(letters), name, std::move(change));
}

SearchControls::ToggleButton SearchControls::CreateCaseOption(std::function<void(bool isOn)> change) const
{
    return CreateLetterOption(L"Aa", CurrentTexts().matchCase(), std::move(change));
}

SearchControls::ToggleButton SearchControls::CreateWordOption(std::function<void(bool isOn)> change) const
{
    const Controls::TextBlock word = CreateLetters(L"ab");
    word.TextDecorations(winrt::Windows::UI::Text::TextDecorations::Underline);
    return CreateToggle(word, CurrentTexts().wholeWords(), std::move(change));
}

SearchControls::ToggleButton SearchControls::CreatePatternOption(std::function<void(bool isOn)> change) const
{
    return CreateLetterOption(L".*", CurrentTexts().usePattern(), std::move(change));
}

void SearchControls::Connect(Button const& button, std::function<void()> click) const
{
    button.Click([&errors = m_errors, context = m_context, click = std::move(click)](auto&&, auto&&) {
        errors.Guard(context, click);
    });
}

SearchControls::Button SearchControls::CreateIconButton(slipway::IconName icon, const wchar_t* name,
                                                        std::function<void()> click) const
{
    const Button button;
    button.Style(ThemeResource<ElementStyle>(L"ToolbarButtonStyle"));
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    Describe(button, name);
    Connect(button, std::move(click));
    return button;
}

SearchControls::Button SearchControls::CreateTextButton(const wchar_t* name,
                                                        std::function<void()> click) const
{
    const Button button;
    button.Style(ThemeResource<ElementStyle>(L"DialogButtonStyle"));
    button.Content(winrt::box_value(name));
    Connect(button, std::move(click));
    return button;
}

SearchControls::Button SearchControls::CreateCloseButton(std::function<void()> close) const
{
    const Button button;
    button.Style(ThemeResource<ElementStyle>(L"TabCloseButtonStyle"));
    button.Content(ThemeResource<DataTemplate>(L"CloseGlyph").LoadContent());
    Automation::AutomationProperties::SetName(button, slipway::CurrentTexts().close());
    Connect(button, std::move(close));
    return button;
}

void SearchControls::CloseWithEscape(UIElement const& element, std::function<void()> close) const
{
    element.KeyDown([&errors = m_errors, context = m_context,
                     close = std::move(close)](auto&&, Input::KeyRoutedEventArgs const& args) {
        if (args.Key() == VirtualKey::Escape)
        {
            args.Handled(true);
            errors.Guard(context, close);
        }
    });
}

} // namespace tystie
