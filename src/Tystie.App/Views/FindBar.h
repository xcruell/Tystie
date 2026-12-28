#pragma once

#include "ViewModels/SearchViewModel.h"
#include "Views/SearchControls.h"

namespace tystie
{

// The fields and buttons for finding and replacing, above the text.
class FindBar
{
public:
    // focusEditor gives the keyboard back to the text.
    FindBar(SearchViewModel& search, std::function<void()> focusEditor, slipway::IconProvider& icons,
            slipway::ErrorReporter& errors);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Opens it if necessary, and moves the keyboard there.
    void Show(bool canReplace);
    void Update();

private:
    void ChangeQuery();
    void Close();
    [[nodiscard]] std::string Replacement() const;

    SearchViewModel& m_search;
    std::function<void()> m_focusEditor;
    slipway::ErrorReporter& m_errors;
    SearchControls m_controls;
    SearchControls::Panel m_bar;
    SearchControls::Panel m_replaceRow{SearchControls::CreateRow()};
    SearchControls::TextBox m_text{nullptr};
    SearchControls::TextBox m_replacement{nullptr};
    SearchControls::ToggleButton m_case{nullptr};
    SearchControls::ToggleButton m_words{nullptr};
    SearchControls::ToggleButton m_pattern{nullptr};
    SearchControls::ToggleButton m_selection{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_count{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_problem{nullptr};
};

} // namespace tystie
