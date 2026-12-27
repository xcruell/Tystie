#pragma once

#include <winrt/Slipway.h>

#include "MainWindow.g.h"

#include "Composition/Services.h"
#include "Slipway/Commands/WindowCommands.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/TabStrip.h"
#include "Slipway/Themes/DesktopGlass.h"
#include "Slipway/Window/WindowFrame.h"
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
    void ShowMenu();
    void ShowEditorMenu(Windows::Foundation::Point position);
    // The commands with these names, in this order. An empty name stands for a line.
    void AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const;
    void AddRecentFiles(slipway::CommandMenu& menu) const;
    void SearchCommands();
    void ToggleSettings();
    // Shows the active document and its state.
    void Update();
    void Paint();
    void OpenFiles();
    void GoToLine();

    tystie::Services& m_services;
    std::function<void()> m_changeLanguage;
    std::optional<Takeover> m_takeover;
    bool m_isReplaced{};
    std::unique_ptr<slipway::WindowFrame> m_frame;
    com_ptr<slipway::DesktopGlass> m_glass;
    std::unique_ptr<slipway::WindowCommands> m_commands;
    std::unique_ptr<slipway::TabStrip> m_tabs;
    std::unique_ptr<tystie::StatusBar> m_statusBar;
    // Only while the settings are visible.
    std::unique_ptr<tystie::SettingsPage> m_settingsPage;
};

} // namespace winrt::Tystie::implementation
