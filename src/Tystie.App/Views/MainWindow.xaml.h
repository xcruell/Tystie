#pragma once

#include <winrt/Slipway.h>

#include "MainWindow.g.h"

#include "Composition/Services.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/SplitPanes.h"
#include "Slipway/Themes/DesktopGlass.h"
#include "Slipway/Window/WindowFrame.h"
#include "Editor/ColorSwatches.h"
#include "Views/ComparePage.h"
#include "Views/CompareSources.h"
#include "Views/DocumentTabs.h"
#include "Views/FindBar.h"
#include "Views/FolderSearchPanel.h"
#include "Views/FollowBar.h"
#include "Views/MarkdownView.h"
#include "Views/MatchMarks.h"
#include "Views/SettingsPage.h"
#include "Views/StatusBar.h"

namespace winrt::Tystie::implementation
{

struct MainWindow : MainWindowT<MainWindow>
{
    // What a new window needs to take the place of this one.
    struct Takeover
    {
        slipway::WindowPlace place;
        std::function<void()> arrived;
        bool isShowingSettings{};
    };

    MainWindow(tystie::Services& services, std::function<void()> changeLanguage,
               std::optional<Takeover> takeover);

    void InitializeComponent();

    [[nodiscard]] Takeover HandOver(std::function<void()> arrived);
    void ComeToFront();

private:
    void ConnectWindow();
    void ConnectDocuments();
    void AcceptFiles();
    void Finish();
    void AddCommands();
    void AddSearchCommands();
    void AddFollowCommand();
    void AddViewCommands();
    // Once for each time that such a text appears.
    void ReportMissingWrap();
    void Zoom(int zoom);
    void ShowMenu();
    void ShowEditorMenu(Windows::Foundation::Point position);
    // The commands with these names, in this order. An empty name stands for a line.
    void AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const;
    void AddRecentFiles(slipway::CommandMenu& menu) const;
    void AddViewOptions(slipway::CommandMenu& menu) const;
    // Null for a name that no command has.
    [[nodiscard]] const slipway::Command* FindCommand(const wchar_t* name) const;
    void SearchCommands();
    void ToggleSettings();
    // Shows the active document and its state.
    void Update();
    void Paint();
    void OpenFiles();
    void GoToLine();
    void Find(bool canReplace);
    void FindInFolder();
    void ShowComparison();
    // Settings or a comparison. Without content, the text comes back.
    void ShowPage(Microsoft::UI::Xaml::FrameworkElement const& content);
    void ClosePages();
    [[nodiscard]] tystie::SyntaxPalette ReadPalette();
    void ShowMatches();
    // Only while there is nothing but an empty text.
    void UpdateStartPage();
    void UpdateSwatches();
    void TogglePreview();
    void ShowPreview(tystie::PreviewPlace place);
    // For something that happens in the text, while only the preview is visible.
    void ShowText();
    // Shows or hides it, depending on the active document.
    void UpdatePreview();

    tystie::Services& m_services;
    std::function<void()> m_changeLanguage;
    std::optional<Takeover> m_takeover;
    bool m_isReplaced{};
    // Although the user wants to wrap.
    bool m_isUnwrapped{};
    std::unique_ptr<slipway::WindowFrame> m_frame;
    com_ptr<slipway::DesktopGlass> m_glass;
    std::unique_ptr<slipway::WindowCommands> m_commands;
    std::unique_ptr<tystie::DocumentTabs> m_tabs;
    std::unique_ptr<tystie::StatusBar> m_statusBar;
    std::unique_ptr<tystie::FollowBar> m_followBar;
    std::unique_ptr<tystie::FindBar> m_findBar;
    std::unique_ptr<tystie::FolderSearchPanel> m_folderSearch;
    std::unique_ptr<tystie::CompareSources> m_compareSources;
    std::unique_ptr<tystie::ComparePage> m_comparePage;
    std::unique_ptr<tystie::ColorSwatches> m_swatches;
    std::unique_ptr<slipway::SplitPanes> m_panes;
    // Only while it is visible.
    std::unique_ptr<tystie::MarkdownView> m_preview;
    // As it is on the screen.
    tystie::PreviewPlace m_previewPlace{};
    tystie::MatchMarks m_marks;
    // What m_marks shows.
    std::shared_ptr<const tystie::SearchViewModel::Matches> m_shownMatches;
    // Only while the settings are visible.
    std::unique_ptr<tystie::SettingsPage> m_settingsPage;
};

} // namespace winrt::Tystie::implementation
