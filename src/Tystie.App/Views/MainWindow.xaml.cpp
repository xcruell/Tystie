#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/CommandSearch.h"
#include "Slipway/Settings/Welcome.h"
#include "Themes/Icons.h"
#include "Views/DocumentDialogs.h"

namespace winrt::Tystie::implementation
{

namespace Icon = tystie::Icon;
using namespace Microsoft::UI::Xaml;

MainWindow::MainWindow(tystie::Services& services, std::function<void()> changeLanguage,
                       std::optional<Takeover> takeover)
    : m_services{services}, m_changeLanguage{std::move(changeLanguage)}, m_takeover{std::move(takeover)}
{
}

void MainWindow::InitializeComponent()
{
    MainWindowT::InitializeComponent();
    ConnectWindow();
    AddCommands();
    AcceptFiles();
    WindowSurface().Loaded(m_services.errors.Handler(
        get_weak(), L"Documents", [](MainWindow& self, auto&&, auto&&) { self.ConnectDocuments(); }));
    slipway::WelcomeAtFirstStart(
        WindowSurface(), tystie::Identity.name, Icon::Tystie,
        {m_services.settings, m_services.themes, m_services.icons, m_services.dialogs, m_services.errors},
        m_changeLanguage);
    if (auto takeover = std::exchange(m_takeover, std::nullopt))
    {
        if (takeover->isShowingSettings)
        {
            ToggleSettings();
            m_settingsPage->OpenLanguage();
        }
        m_frame->TakePlace(takeover->place, std::move(takeover->arrived));
        return;
    }
    m_frame->Restore(m_services.settings.Current().shared.window);
}

void MainWindow::ConnectWindow()
{
    m_frame = std::make_unique<slipway::WindowFrame>(*this, WindowSurface(), TitleBarView(),
                                                     m_services.platform, m_services.errors);
    m_glass = make_self<slipway::DesktopGlass>(AppWindow(), m_frame->Backdrop(), DesktopLayer(),
                                               m_services.wallpaper, m_services.errors);
    m_services.themes.Connect(WindowSurface(), {DesktopLayer(), ImageLayer(), PaneSurface()}, m_glass);
    m_services.background->Connect(ImageLayer(), {.row = 1, .rows = 3});
    m_services.notices.Connect(WindowSurface());
    TitleBarView().Logo(m_services.icons.Get(Icon::Tystie));
    m_frame->AskBeforeClosing([weakSelf = get_weak()] {
        const auto self = weakSelf.get();
        return !self || self->m_services.documents.MayClose([weakSelf] {
            if (const auto window = weakSelf.get();
                window && window->m_services.documents.MayClose([weakSelf] {
                    if (const auto again = weakSelf.get())
                    {
                        again->Close();
                    }
                }))
            {
                window->Close();
            }
        });
    });
    WindowSurface().ActualThemeChanged(m_services.errors.Handler(
        get_weak(), L"Theme", [](MainWindow& self, auto&&, auto&&) { self.Paint(); }));
    Activated([weakSelf = get_weak()](auto&&, WindowActivatedEventArgs const& args) {
        const auto self = weakSelf.get();
        if (!self)
        {
            return;
        }
        self->m_services.errors.Guard(L"Glass", [&] { self->m_glass->Refresh(); });
        if (args.WindowActivationState() != WindowActivationState::Deactivated)
        {
            self->m_services.documents.CheckFiles();
        }
    });
    Closed([weakSelf = get_weak()](auto&&, auto&&) {
        if (const auto self = weakSelf.get())
        {
            self->Finish();
        }
    });
}

void MainWindow::ConnectDocuments()
{
    tystie::DocumentsViewModel& documents = m_services.documents;
    m_tabs = std::make_unique<slipway::TabStrip>(
        slipway::TabStrip::Actions{.activate = [&documents](size_t tab) { documents.Activate(tab); },
                                   .close = [&documents](size_t tab) { documents.Close(tab); },
                                   .openNew = [&documents] { documents.AddNew(); }},
        m_services.icons, m_services.errors);
    TitleBarView().Center(m_tabs->Element());
    m_statusBar = std::make_unique<tystie::StatusBar>(
        documents,
        [weakSelf = get_weak()] {
            if (const auto self = weakSelf.get())
            {
                self->GoToLine();
            }
        },
        m_services.icons, m_services.errors);
    StatusBarHost().Child(m_statusBar->Element());
    const auto withSelf = [weakSelf = get_weak()](auto action) {
        return [weakSelf, action](auto... values) {
            if (const auto self = weakSelf.get())
            {
                action(*self, values...);
            }
        };
    };
    documents.Connect(
        WindowSurface().XamlRoot(),
        tystie::CreateDocumentQuestions(WindowSurface(), m_services.dialogs, m_services.errors),
        withSelf([](MainWindow& self) { self.Update(); }),
        withSelf([](MainWindow& self) { self.m_statusBar->Update(); }),
        withSelf([](MainWindow& self, Windows::Foundation::Point point) { self.ShowEditorMenu(point); }));
    Update();
}

void MainWindow::AcceptFiles()
{
    using Windows::ApplicationModel::DataTransfer::DataPackageOperation;
    using Windows::ApplicationModel::DataTransfer::StandardDataFormats;
    // Text belongs to the editor, which is asked first.
    WindowSurface().AddHandler(UIElement::DragOverEvent(),
                               box_value(DragEventHandler{[](auto&&, DragEventArgs const& args) {
                                   if (args.DataView().Contains(StandardDataFormats::StorageItems()))
                                   {
                                       args.AcceptedOperation(DataPackageOperation::Copy);
                                       args.Handled(true);
                                   }
                               }}),
                               true);
    WindowSurface().AddHandler(
        UIElement::DropEvent(),
        box_value(
            DragEventHandler{[weakSelf = get_weak()](auto&&, DragEventArgs const& args) -> fire_and_forget {
                const auto self = weakSelf.get();
                if (!self || !args.DataView().Contains(StandardDataFormats::StorageItems()))
                {
                    co_return;
                }
                tystie::Services& services = self->m_services;
                try
                {
                    args.Handled(true);
                    const auto items = co_await args.DataView().GetStorageItemsAsync();
                    tystie::LaunchRequest request;
                    for (Windows::Storage::IStorageItem const& item : items)
                    {
                        if (item.IsOfType(Windows::Storage::StorageItemTypes::File))
                        {
                            request.files.emplace_back(item.Path());
                        }
                    }
                    services.documents.Open(request);
                }
                catch (...)
                {
                    services.errors.ReportCurrentException(L"Dropped files");
                }
            }}),
        true);
}

MainWindow::Takeover MainWindow::HandOver(std::function<void()> arrived)
{
    m_isReplaced = true;
    m_frame->SkipAnimations(true);
    m_services.documents.Disconnect();
    return {m_frame->Place(), std::move(arrived), m_settingsPage != nullptr};
}

void MainWindow::ComeToFront()
{
    m_frame->ComeToFront();
}

void MainWindow::Finish()
{
    m_services.errors.Guard(L"Glass", [&] { m_glass->Disconnect(); });
    m_settingsPage.reset();
    m_commands.reset();
    if (m_isReplaced)
    {
        return;
    }
    m_services.documents.Disconnect();
    m_services.dialogs.Clear();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    m_services.errors.Guard(L"Window", [&] {
        m_services.settings.Change(
            [&](tystie::Settings& settings) { settings.shared.window = m_frame->Position(); });
    });
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.logger.Write(slipway::LogLevel::Info, L"Main window", L"Window closed");
}

void MainWindow::AddCommands()
{
    using tystie::EditCommand;
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    constexpr auto Control = VirtualKeyModifiers::Control;
    constexpr auto Shift = VirtualKeyModifiers::Shift;
    m_commands = std::make_unique<slipway::WindowCommands>(WindowSurface(), m_services.shortcuts,
                                                           m_services.icons, m_services.errors);
    const auto add = [this](
                         const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                         std::optional<slipway::Shortcut> shortcut, auto execute,
                         std::function<bool()> canExecute = [] { return true; },
                         Controls::Button const& button = nullptr) {
        m_commands->Add({.id = slipway::CommandName{id},
                         .name = name,
                         .shortcut = std::move(shortcut),
                         .canExecute = std::move(canExecute),
                         .execute =
                             [weakSelf = get_weak(), execute] {
                                 if (const auto self = weakSelf.get())
                                 {
                                     execute(*self);
                                 }
                             },
                         .isChecked = [] { return false; },
                         .icon = icon},
                        button);
    };
    // The editor itself handles their keys.
    const auto addEdit = [&](const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                             const wchar_t* keys, EditCommand command) {
        const auto& documents = m_services.documents;
        add(
            id, name, icon, slipway::Shortcut{.key = VirtualKey::None, .handledElsewhere = keys},
            [&documents, command](MainWindow&) { documents.Active().editor->Execute(command); },
            [&documents, command] { return documents.Active().editor->CanExecute(command); });
    };
    const tystie::Texts& texts = tystie::CurrentTexts();
    const slipway::Texts& common = slipway::CurrentTexts();
    const auto withControl = [&](const wchar_t* key) {
        return std::wstring{common.controlKey()} + L"+" + key;
    };

    add(
        L"menu", texts.menu(), Icon::More, slipway::Shortcut{VirtualKey::F10},
        [](MainWindow& self) { self.ShowMenu(); }, [] { return true; }, MenuButton());
    add(L"newFile", texts.newFile(), Icon::NewFile, slipway::Shortcut{VirtualKey::N, Control},
        [](MainWindow& self) { self.m_services.documents.AddNew(); });
    add(L"open", texts.open(), Icon::Open, slipway::Shortcut{VirtualKey::O, Control},
        [](MainWindow& self) { self.OpenFiles(); });
    add(L"save", common.save(), Icon::Save, slipway::Shortcut{VirtualKey::S, Control},
        [](MainWindow& self) { self.m_services.documents.Save(); });
    add(L"saveAs", texts.saveAs(), Icon::SaveAs, slipway::Shortcut{VirtualKey::S, Control | Shift},
        [](MainWindow& self) { self.m_services.documents.SaveAs(); });
    add(L"closeTab", common.closeTab(), Icon::CloseTab, slipway::Shortcut{VirtualKey::W, Control},
        [](MainWindow& self) { self.m_services.documents.CloseActive(); });
    const auto hasSeveralTabs = [this] { return m_services.documents.All().HasSeveral(); };
    add(
        L"nextTab", texts.nextTab(), Icon::Next, slipway::Shortcut{VirtualKey::Tab, Control},
        [](MainWindow& self) { self.m_services.documents.ActivateNext(); }, hasSeveralTabs);
    add(
        L"previousTab", texts.previousTab(), Icon::Previous,
        slipway::Shortcut{VirtualKey::Tab, Control | Shift},
        [](MainWindow& self) { self.m_services.documents.ActivatePrevious(); }, hasSeveralTabs);
    addEdit(L"undo", texts.undo(), Icon::Undo, withControl(L"Z").c_str(), EditCommand::Undo);
    addEdit(L"redo", texts.redo(), Icon::Redo, withControl(L"Y").c_str(), EditCommand::Redo);
    addEdit(L"cut", texts.cut(), Icon::Cut, withControl(L"X").c_str(), EditCommand::Cut);
    addEdit(L"copy", texts.copy(), Icon::Copy, withControl(L"C").c_str(), EditCommand::Copy);
    addEdit(L"paste", texts.paste(), Icon::Paste, withControl(L"V").c_str(), EditCommand::Paste);
    addEdit(L"delete", texts.remove(), Icon::Delete, common.deleteKey(), EditCommand::Delete);
    addEdit(L"selectAll", texts.selectAll(), Icon::SelectAll, withControl(L"A").c_str(),
            EditCommand::SelectAll);
    add(L"goToLine", texts.goToLine(), Icon::GoTo, slipway::Shortcut{VirtualKey::G, Control},
        [](MainWindow& self) { self.GoToLine(); });
    add(L"commandSearch", common.commandSearch(), Icon::Search,
        slipway::Shortcut{VirtualKey::P, Control | Shift}, [](MainWindow& self) { self.SearchCommands(); });
    add(
        L"settings", common.settings(), Icon::Settings, std::nullopt,
        [](MainWindow& self) { self.ToggleSettings(); }, [] { return true; }, SettingsButton());
}

void MainWindow::AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const
{
    for (const wchar_t* name : names)
    {
        const auto found = std::ranges::find_if(m_commands->All(), [name](const slipway::Command& command) {
            return *command.id == slipway::CommandName{name};
        });
        if (found == m_commands->All().end())
        {
            menu.AddSeparator();
        }
        else
        {
            menu.Add(*found);
        }
    }
}

void MainWindow::ShowMenu()
{
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    AddToMenu(menu, {L"newFile", L"open"});
    AddRecentFiles(menu);
    AddToMenu(menu, {L"save", L"saveAs", L"closeTab", L"", L"undo", L"redo", L"goToLine", L"",
                     L"commandSearch", L"settings"});
    menu.Show(MenuButton(), std::nullopt);
}

void MainWindow::AddRecentFiles(slipway::CommandMenu& menu) const
{
    std::vector<slipway::Command> files;
    for (const std::wstring& path : m_services.recentFiles.All())
    {
        files.push_back(
            {.name = path,
             .canExecute = [] { return true; },
             .execute = [&documents = m_services.documents, path] { documents.Open({.files = {path}}); },
             .isChecked = [] { return false; }});
    }
    if (!files.empty())
    {
        menu.AddOptions(tystie::CurrentTexts().recentFiles(), Icon::Recent, {files});
    }
}

void MainWindow::ShowEditorMenu(Windows::Foundation::Point position)
{
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    AddToMenu(menu, {L"undo", L"redo", L"", L"cut", L"copy", L"paste", L"delete", L"", L"selectAll"});
    menu.Show(m_services.documents.Active().editor->Element(), position);
}

void MainWindow::SearchCommands()
{
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    std::vector<slipway::Command> commands = m_commands->All();
    std::erase_if(commands, [](const slipway::Command& command) {
        return *command.id == slipway::CommandName{L"commandSearch"} ||
               *command.id == slipway::CommandName{L"menu"};
    });
    slipway::ShowCommandSearch(WindowSurface(), std::move(commands), m_services.dialogs, m_services.icons,
                               m_services.errors);
}

void MainWindow::ToggleSettings()
{
    if (m_settingsPage)
    {
        m_settingsPage.reset();
        Update();
        return;
    }
    const auto run = [weakSelf = get_weak()](void (MainWindow::*action)()) {
        return [weakSelf, action] {
            if (const auto self = weakSelf.get())
            {
                ((*self).*action)();
            }
        };
    };
    m_settingsPage = std::make_unique<tystie::SettingsPage>(
        m_services, *m_commands,
        tystie::SettingsPage::Actions{.close = run(&MainWindow::ToggleSettings),
                                      .changeLanguage = m_changeLanguage,
                                      .closeWindow = [weakSelf = get_weak()] {
                                          if (const auto self = weakSelf.get())
                                          {
                                              self->Close();
                                          }
                                      }});
    PageHost().Child(m_settingsPage->Element());
    StatusBarHost().Visibility(Visibility::Collapsed);
}

void MainWindow::Update()
{
    const auto& documents = m_services.documents.All();
    std::vector<slipway::TabHeader> tabs;
    for (const tystie::DocumentRef& document : documents.All())
    {
        tabs.push_back({.name = document->name,
                        .toolTip = document->path.empty() ? document->name : document->path,
                        .icon = m_services.icons.Get(Icon::Text),
                        .state = document == documents.Active() ? slipway::TabState::Active
                                                                : slipway::TabState::Inactive,
                        .hasUnsavedChanges = document->HasUnsavedChanges()});
    }
    m_tabs->Show(tabs);
    const tystie::Document& active = *documents.Active();
    Title(std::format(L"{} - {}", active.name, tystie::Identity.name));
    m_statusBar->Update();
    const Controls::Control editor = active.editor->Element();
    if (PageHost().Child() != editor)
    {
        // Choosing a tab also leaves the settings.
        m_settingsPage.reset();
        StatusBarHost().Visibility(Visibility::Visible);
        PageHost().Child(editor);
        Paint();
        active.editor->Focus();
    }
}

void MainWindow::Paint()
{
    const bool isDark = WindowSurface().ActualTheme() == ElementTheme::Dark;
    m_services.documents.Active().editor->Show(tystie::ReadSyntaxPalette(m_services.themes, isDark));
}

void MainWindow::OpenFiles()
{
    tystie::ChooseFiles(
        AppWindow().Id(),
        [weakSelf = get_weak()](std::vector<std::wstring> paths) {
            if (const auto self = weakSelf.get())
            {
                self->m_services.documents.Open({.files = std::move(paths)});
            }
        },
        m_services.errors);
}

void MainWindow::GoToLine()
{
    if (m_services.dialogs.IsShowing())
    {
        return;
    }
    tystie::AskForLine(
        WindowSurface(), m_services.documents.Active().editor->Caret(),
        [weakSelf = get_weak()](size_t line) {
            if (const auto self = weakSelf.get())
            {
                const tystie::Document& document = self->m_services.documents.Active();
                document.editor->GoToLine(line);
                document.editor->Focus();
            }
        },
        m_services.dialogs, m_services.errors);
}

} // namespace winrt::Tystie::implementation
