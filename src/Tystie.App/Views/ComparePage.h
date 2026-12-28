#pragma once

#include "Editor/EditorView.h"
#include "ViewModels/CompareViewModel.h"
#include "Views/MatchMarks.h"
#include "Views/SearchControls.h"

namespace tystie
{

// Two texts beside each other that scroll together. Exists as long as it is visible.
class ComparePage
{
public:
    // root belongs to the window that will show it.
    ComparePage(CompareViewModel& compare, winrt::Microsoft::UI::Xaml::XamlRoot const& root,
                std::function<void()> close, slipway::IconProvider& icons, slipway::ErrorReporter& errors);
    ~ComparePage();
    ComparePage(const ComparePage&) = delete;
    ComparePage& operator=(const ComparePage&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Paint(const SyntaxPalette& colors, int zoom);

private:
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateHeader(std::function<void()> close);
    void AddSide(EditorView& editor, EditorView& other, const std::wstring& name,
                 const LanguageDefinition* language, int column);
    void Update();
    void ChangeOptions();
    void GoTo(bool isNext);

    CompareViewModel& m_compare;
    SearchControls m_controls;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_page;
    EditorView m_left;
    EditorView m_right;
    MatchMarks m_marks;
    SearchControls::ToggleButton m_spaces{nullptr};
    SearchControls::ToggleButton m_lineEndings{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_count{nullptr};
    // The one that the user has gone to, as an index of the differences.
    std::optional<size_t> m_current;
};

} // namespace tystie
