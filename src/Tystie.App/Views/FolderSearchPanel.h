#pragma once

#include "Slipway.Core/Shell/FileChooser.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "ViewModels/FolderSearchViewModel.h"
#include "Views/SearchControls.h"

namespace tystie
{

// The fields for finding in a folder, and the results, below the text.
class FolderSearchPanel
{
public:
    struct Environment
    {
        const slipway::FileChooser& chooser;
        slipway::DialogQueue& dialogs;
        slipway::WheelScrolling& scrolling;
        slipway::IconProvider& icons;
        slipway::ErrorReporter& errors;
    };

    FolderSearchPanel(FolderSearchViewModel& search, std::function<void()> focusEditor,
                      const Environment& environment);
    ~FolderSearchPanel();
    FolderSearchPanel(const FolderSearchPanel&) = delete;
    FolderSearchPanel& operator=(const FolderSearchPanel&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Starts with this text and folder. An empty one leaves what is already there.
    void Show(const std::wstring& text, const std::wstring& folder);

private:
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateRow(size_t index);
    [[nodiscard]] SearchControls::ToggleButton CreateMark(size_t index, const std::wstring& name);
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateFields();
    void ChooseFolder();
    void StartOrStop();
    void AskAboutReplacing();
    void Update();
    void UpdateMarks() const;
    void ShowNewRows();
    void Close();

    FolderSearchViewModel& m_search;
    std::function<void()> m_focusEditor;
    Environment m_environment;
    SearchControls m_controls;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_panel;
    SearchControls::TextBox m_text{nullptr};
    SearchControls::TextBox m_folder{nullptr};
    SearchControls::TextBox m_filter{nullptr};
    SearchControls::TextBox m_replacement{nullptr};
    SearchControls::ToggleButton m_case{nullptr};
    SearchControls::ToggleButton m_words{nullptr};
    SearchControls::ToggleButton m_pattern{nullptr};
    SearchControls::Button m_start{nullptr};
    SearchControls::Button m_replace{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_summary{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::ItemsRepeater m_rows;
    // The indexes of the rows.
    winrt::Windows::Foundation::Collections::IObservableVector<winrt::Windows::Foundation::IInspectable>
        m_indexes{winrt::single_threaded_observable_vector<winrt::Windows::Foundation::IInspectable>()};
    // For what comes back after this object is gone.
    std::shared_ptr<bool> m_isAlive{std::make_shared<bool>(true)};
};

} // namespace tystie
