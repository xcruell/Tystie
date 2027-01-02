#include "pch.h"
#include "Views/MainWindow.xaml.h"
#if __has_include("MainWindow.g.cpp")
#include "MainWindow.g.cpp"
#endif

#include "Language/Texts.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/CommandSearch.h"
#include "Slipway/Controls/StartPage.h"
#include "Slipway/Settings/Welcome.h"
#include "Slipway/Settings/WhatsNew.h"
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
    slipway::TellAboutUpdate(WindowSurface(), tystie::Identity.name, tystie::Version,
                             {m_services.settings, m_services.dialogs, m_services.notices,
                              m_services.scrolling, m_services.errors});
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
    m_services.chooser.Connect(WindowSurface());
    TitleBarView().Logo(m_services.icons.Get(Icon::Tystie));
    m_frame->AskBeforeClosing([weakSelf = get_weak()] {
        const auto self = weakSelf.get();
        // Usually nothing has to be asked, because everything comes back at the next start.
        return !self || self->m_services.session.SaveNow() || self->m_services.documents.MayClose([weakSelf] {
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
    m_tabs = std::make_unique<tystie::DocumentTabs>(
        documents, tystie::TabLookServices{m_services.iconStore, m_services.chooser, m_services.dialogs,
                                           m_services.icons, m_services.errors});
    TitleBarView().Center(m_tabs->Element());
    const auto showPreview = [weakSelf = get_weak()](tystie::PreviewPlace place) {
        if (const auto self = weakSelf.get())
        {
            self->ShowPreview(place);
        }
    };
    m_panes = std::make_unique<slipway::SplitPanes>(std::vector<Controls::Grid>{TextAndPreview()},
                                                    m_services.settings, m_services.errors);
    m_statusBar = std::make_unique<tystie::StatusBar>(
        documents, m_services.preview, m_services.settings.Current().view,
        tystie::StatusBar::Actions{.goToLine =
                                       [weakSelf = get_weak()] {
                                           if (const auto self = weakSelf.get())
                                           {
                                               self->GoToLine();
                                           }
                                       },
                                   .showPreview = showPreview,
                                   .toggleWrap =
                                       [weakSelf = get_weak()] {
                                           if (const auto self = weakSelf.get())
                                           {
                                               self->FindCommand(L"wordWrap")->Run();
                                           }
                                       }},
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
    m_compareSources = std::make_unique<tystie::CompareSources>(
        documents, m_services.compare, m_services.chooser,
        withSelf([](MainWindow& self) { self.ShowComparison(); }), m_services.errors);
    documents.Connect(
        WindowSurface().XamlRoot(),
        tystie::CreateDocumentQuestions(
            WindowSurface(), withSelf([](MainWindow& self) { self.m_compareSources->CompareWithSaved(); }),
            m_services.chooser, m_services.dialogs, m_services.errors),
        withSelf([](MainWindow& self) { self.Update(); }), withSelf([](MainWindow& self) {
            self.m_statusBar->Update();
            self.m_followBar->Update();
            self.UpdateSwatches();
            self.m_services.search.Check();
            self.m_services.preview.Check();
            if (self.m_preview)
            {
                self.m_preview->Follow();
            }
        }),
        withSelf([](MainWindow& self, int zoom) { self.Zoom(zoom); }),
        withSelf([](MainWindow& self, Windows::Foundation::Point point) { self.ShowEditorMenu(point); }));
    m_followBar = std::make_unique<tystie::FollowBar>(documents, m_services.icons, m_services.errors);
    FollowBarHost().Child(m_followBar->Element());
    m_findBar = std::make_unique<tystie::FindBar>(
        m_services.search, [&documents] { documents.Active().editor->Focus(); }, m_services.icons,
        m_services.errors);
    FindBarHost().Child(m_findBar->Element());
    m_folderSearch = std::make_unique<tystie::FolderSearchPanel>(
        m_services.folderSearch, withSelf([](MainWindow& self) {
            self.ShowText();
            self.m_services.documents.Active().editor->Focus();
        }),
        tystie::FolderSearchPanel::Environment{.chooser = m_services.chooser,
                                               .dialogs = m_services.dialogs,
                                               .scrolling = m_services.scrolling,
                                               .icons = m_services.icons,
                                               .errors = m_services.errors});
    FolderSearchHost().Child(m_folderSearch->Element());
    m_swatches = std::make_unique<tystie::ColorSwatches>(m_services.errors);
    SwatchesHost().Child(m_swatches->Element());
    MarksHost().Child(m_marks.Element());
    m_services.preview.Connect(withSelf([](MainWindow& self) {
        if (self.m_preview)
        {
            self.m_preview->Update();
        }
    }));
    Update();
    // Not earlier: The theme can change while the window is loading, and then there is no document yet.
    WindowSurface().ActualThemeChanged(m_services.errors.Handler(
        get_weak(), L"Theme", [](MainWindow& self, auto&&, auto&&) { self.Paint(); }));
    m_services.search.Connect(withSelf([](MainWindow& self) { self.ShowMatches(); }));
}

void MainWindow::UpdateSwatches()
{
    const tystie::Document& document = m_services.documents.Active();
    m_swatches->Show(m_services.settings.Current().view.showsColors ? document.editor.get() : nullptr);
}

void MainWindow::ShowMatches()
{
    m_findBar->Update();
    const tystie::SearchViewModel& search = m_services.search;
    const auto matches = search.IsOpen() ? search.Found() : nullptr;
    if (matches == m_shownMatches)
    {
        return;
    }
    m_shownMatches = matches;
    m_marks.Show(matches ? m_services.documents.Active().editor->PlacesOf(*matches, tystie::MatchMarks::Most)
                         : std::vector<double>{});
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
    m_services.search.Disconnect();
    m_services.preview.Disconnect();
    m_services.folderSearch.Stop();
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
    m_comparePage.reset();
    m_preview.reset();
    m_folderSearch.reset();
    m_commands.reset();
    if (m_isReplaced)
    {
        return;
    }
    m_services.search.Disconnect();
    m_services.preview.Disconnect();
    m_services.folderSearch.Stop();
    m_services.documents.Disconnect();
    m_services.dialogs.Clear();
    m_services.errors.Guard(L"Notices", [&] { m_services.notices.Disconnect(); });
    m_services.errors.Guard(L"Window", [&] {
        m_services.settings.Change(
            [&](tystie::Settings& settings) { settings.shared.window = m_frame->Position(); });
    });
    m_services.errors.Guard(L"Settings", [&] { m_services.settings.SaveNow(); });
    m_services.errors.Guard(L"Update", [&] { m_services.updates.InstallAfterClosing(); });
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
            // Nobody would see what happens to a hidden text.
            [this, &documents, command] {
                return m_previewPlace != tystie::PreviewPlace::Alone &&
                       documents.Active().editor->CanExecute(command);
            });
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
    const auto isEditable = [this] { return !m_services.documents.Active().isFollowed; };
    add(
        L"save", common.save(), Icon::Save, slipway::Shortcut{VirtualKey::S, Control},
        [](MainWindow& self) { self.m_services.documents.Save(); }, isEditable);
    add(
        L"saveAs", texts.saveAs(), Icon::SaveAs, slipway::Shortcut{VirtualKey::S, Control | Shift},
        [](MainWindow& self) { self.m_services.documents.SaveAs(); }, isEditable);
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
    AddSearchCommands();
    AddFollowCommand();
    m_commands->Add(
        {.id = slipway::CommandName{L"preview"},
         .name = texts.preview(),
         .shortcut = slipway::Shortcut{VirtualKey::V, Control | Shift},
         .canExecute = [&preview = m_services.preview] { return preview.IsAvailable(); },
         .execute =
             [weakSelf = get_weak()] {
                 if (const auto self = weakSelf.get())
                 {
                     self->TogglePreview();
                 }
             },
         .isChecked = [&preview =
                           m_services.preview] { return preview.Place() != tystie::PreviewPlace::Hidden; },
         .icon = Icon::Preview});
    m_commands->Add(
        {.id = slipway::CommandName{L"previewOnly"},
         .name = texts.previewOnly(),
         .canExecute = [&preview = m_services.preview] { return preview.IsAvailable(); },
         .execute =
             [weakSelf = get_weak()] {
                 if (const auto self = weakSelf.get())
                 {
                     using tystie::PreviewPlace;
                     self->ShowPreview(self->m_previewPlace == PreviewPlace::Alone ? PreviewPlace::Hidden
                                                                                   : PreviewPlace::Alone);
                 }
             },
         .isChecked = [&preview =
                           m_services.preview] { return preview.Place() == tystie::PreviewPlace::Alone; },
         .icon = Icon::Preview});
    AddViewCommands();
}

void MainWindow::AddFollowCommand()
{
    auto& documents = m_services.documents;
    m_commands->Add(
        {.id = slipway::CommandName{L"followLive"},
         .name = tystie::CurrentTexts().followLive(),
         .canExecute =
             [&documents] { return documents.Active().isFollowed || documents.Active().CanBeFollowed(); },
         .execute = [&documents] { documents.Follow(!documents.Active().isFollowed); },
         .isChecked = [&documents] { return documents.Active().isFollowed; },
         .icon = Icon::FollowLog});
}

void MainWindow::AddSearchCommands()
{
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    const auto add = [this](const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                            slipway::Shortcut shortcut, auto execute) {
        m_commands->Add({.id = slipway::CommandName{id},
                         .name = name,
                         .shortcut = std::move(shortcut),
                         .canExecute = [] { return true; },
                         .execute =
                             [weakSelf = get_weak(), execute] {
                                 if (const auto self = weakSelf.get())
                                 {
                                     execute(*self);
                                 }
                             },
                         .isChecked = [] { return false; },
                         .icon = icon});
    };
    const tystie::Texts& texts = tystie::CurrentTexts();
    add(L"find", texts.find(), Icon::Search, {VirtualKey::F, VirtualKeyModifiers::Control},
        [](MainWindow& self) { self.Find(false); });
    add(L"replace", texts.replace(), Icon::Replace, {VirtualKey::H, VirtualKeyModifiers::Control},
        [](MainWindow& self) { self.Find(true); });
    add(L"findInFolder", texts.findInFolder(), Icon::SearchFolder,
        {VirtualKey::F, VirtualKeyModifiers::Control | VirtualKeyModifiers::Shift},
        [](MainWindow& self) { self.FindInFolder(); });
    add(L"findNext", texts.findNext(), Icon::Next, {VirtualKey::F3}, [](MainWindow& self) {
        self.ShowText();
        self.m_services.search.SelectNext();
    });
    add(L"findPrevious", texts.findPrevious(), Icon::Previous, {VirtualKey::F3, VirtualKeyModifiers::Shift},
        [](MainWindow& self) {
            self.ShowText();
            self.m_services.search.SelectPrevious();
        });
}

void MainWindow::Find(bool canReplace)
{
    if (m_settingsPage || m_comparePage)
    {
        ClosePages();
        Update();
    }
    ShowText();
    m_findBar->Show(canReplace);
}

void MainWindow::FindInFolder()
{
    if (m_settingsPage || m_comparePage)
    {
        ClosePages();
        Update();
    }
    const tystie::Document& document = m_services.documents.Active();
    // More than a few words are not meant to be found.
    constexpr size_t LongestText = 200;
    const tystie::TextRange selection = document.editor->Selection();
    std::wstring text;
    if (selection.length <= LongestText)
    {
        text = slipway::FromUtf8(document.editor->Text(selection)).value();
        text.resize(std::min(text.size(), text.find_first_of(L"\r\n")));
    }
    m_folderSearch->Show(text, document.path.empty()
                                   ? std::wstring{}
                                   : std::filesystem::path{document.path}.parent_path().wstring());
}

void MainWindow::AddViewCommands()
{
    using tystie::ViewSettings;
    using Windows::System::VirtualKey;
    using Windows::System::VirtualKeyModifiers;
    const auto add = [this](
                         const wchar_t* id, const wchar_t* name, slipway::IconName icon,
                         std::optional<slipway::Shortcut> shortcut, auto execute,
                         std::function<bool()> isChecked = [] { return false; }) {
        m_commands->Add({.id = slipway::CommandName{id},
                         .name = name,
                         .shortcut = std::move(shortcut),
                         .canExecute = [] { return true; },
                         .execute =
                             [weakSelf = get_weak(), execute] {
                                 if (const auto self = weakSelf.get())
                                 {
                                     execute(*self);
                                 }
                             },
                         .isChecked = std::move(isChecked),
                         .icon = icon});
    };
    const auto addSwitch = [&](const wchar_t* id, const wchar_t* name, bool ViewSettings::* value,
                               std::optional<slipway::Shortcut> shortcut = std::nullopt) {
        auto& settings = m_services.settings;
        add(
            id, name, Icon::View, std::move(shortcut),
            [value](MainWindow& self) {
                self.m_services.settings.Change(
                    [value](tystie::Settings& all) { all.view.*value = !(all.view.*value); });
                self.Paint();
                self.UpdateSwatches();
                self.ReportMissingWrap();
            },
            [&settings, value] { return settings.Current().view.*value; });
    };
    const tystie::Texts& texts = tystie::CurrentTexts();
    addSwitch(L"lineNumbers", texts.lineNumbers(), &ViewSettings::showsLineNumbers);
    addSwitch(L"folding", texts.folding(), &ViewSettings::folds);
    addSwitch(L"matchBraces", texts.matchBraces(), &ViewSettings::matchesBraces);
    addSwitch(L"whitespace", texts.showWhitespace(), &ViewSettings::showsWhitespace);
    addSwitch(L"indentation", texts.indentGuides(), &ViewSettings::showsIndentation);
    addSwitch(L"colorCodes", texts.colorCodes(), &ViewSettings::showsColors);
    addSwitch(L"wordWrap", texts.wordWrap(), &ViewSettings::wraps,
              slipway::Shortcut{VirtualKey::Z, VirtualKeyModifiers::Menu});
    add(L"foldAll", texts.foldAll(), Icon::View, std::nullopt,
        [](MainWindow& self) { self.m_services.documents.Active().editor->FoldAll(true); });
    add(L"unfoldAll", texts.unfoldAll(), Icon::View, std::nullopt,
        [](MainWindow& self) { self.m_services.documents.Active().editor->FoldAll(false); });
    const auto addZoom = [&](const wchar_t* id, const wchar_t* name, slipway::IconName icon, int key,
                             int step) {
        add(id, name, icon, slipway::Shortcut{static_cast<VirtualKey>(key), VirtualKeyModifiers::Control},
            [step](MainWindow& self) {
                self.Zoom(step == 0 ? 0 : self.m_services.settings.Current().view.zoom + step);
            });
    };
    addZoom(L"zoomIn", texts.zoomIn(), Icon::ZoomIn, VK_OEM_PLUS, 1);
    addZoom(L"zoomOut", texts.zoomOut(), Icon::ZoomOut, VK_OEM_MINUS, -1);
    addZoom(L"resetZoom", texts.resetZoom(), Icon::Undo, '0', 0);
}

void MainWindow::Zoom(int zoom)
{
    using tystie::ViewSettings;
    const int allowed = std::clamp(zoom, ViewSettings::LeastZoom, ViewSettings::MostZoom);
    if (allowed != m_services.settings.Current().view.zoom)
    {
        m_services.settings.Change([allowed](tystie::Settings& all) { all.view.zoom = allowed; });
        Paint();
    }
}

const slipway::Command* MainWindow::FindCommand(const wchar_t* name) const
{
    const auto& commands = m_commands->All();
    const auto found = std::ranges::find_if(commands, [name](const slipway::Command& command) {
        return *command.id == slipway::CommandName{name};
    });
    return found == commands.end() ? nullptr : &*found;
}

void MainWindow::AddToMenu(slipway::CommandMenu& menu, std::initializer_list<const wchar_t*> names) const
{
    for (const wchar_t* name : names)
    {
        if (const slipway::Command* const command = FindCommand(name))
        {
            menu.Add(*command);
        }
        else
        {
            menu.AddSeparator();
        }
    }
}

void MainWindow::ShowMenu()
{
    slipway::CommandMenu menu{m_services.icons, m_services.errors};
    AddToMenu(menu, {L"newFile", L"open"});
    AddRecentFiles(menu);
    AddToMenu(menu, {L"save", L"saveAs", L"closeTab", L"", L"undo", L"redo", L"", L"find", L"replace",
                     L"findInFolder", L"goToLine", L"", L"followLive", L"preview", L"previewOnly"});
    m_compareSources->AddTo(menu);
    menu.AddSeparator();
    AddViewOptions(menu);
    AddToMenu(menu, {L"commandSearch", L"settings"});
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

void MainWindow::AddViewOptions(slipway::CommandMenu& menu) const
{
    const auto commands = [this](std::initializer_list<const wchar_t*> names) {
        std::vector<slipway::Command> found;
        for (const wchar_t* name : names)
        {
            found.push_back(*FindCommand(name));
        }
        return found;
    };
    menu.AddOptions(tystie::CurrentTexts().view(), Icon::View,
                    {commands({L"lineNumbers", L"folding", L"matchBraces", L"whitespace", L"indentation",
                               L"colorCodes", L"wordWrap"}),
                     commands({L"foldAll", L"unfoldAll"}), commands({L"zoomIn", L"zoomOut", L"resetZoom"})});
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
        ClosePages();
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
    m_comparePage.reset();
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
    ShowPage(m_settingsPage->Element());
}

void MainWindow::ShowPage(FrameworkElement const& content)
{
    const bool isText = content == nullptr;
    PageHost().Child(content);
    EditorPane().Visibility(isText ? Visibility::Visible : Visibility::Collapsed);
    StatusBarHost().Visibility(isText ? Visibility::Visible : Visibility::Collapsed);
}

void MainWindow::ClosePages()
{
    m_settingsPage.reset();
    m_comparePage.reset();
    ShowPage(nullptr);
}

void MainWindow::ShowComparison()
{
    m_settingsPage.reset();
    m_comparePage = std::make_unique<tystie::ComparePage>(
        m_services.compare, WindowSurface().XamlRoot(),
        [weakSelf = get_weak()] {
            if (const auto self = weakSelf.get())
            {
                self->ClosePages();
                self->Update();
                self->m_services.documents.Active().editor->Focus();
            }
        },
        m_services.icons, m_services.errors);
    m_comparePage->Paint(ReadPalette(), m_services.settings.Current().view.zoom);
    ShowPage(m_comparePage->Element());
}

void MainWindow::Update()
{
    m_tabs->Update();
    const tystie::Document& active = m_services.documents.Active();
    Title(std::format(L"{} - {}", active.name, tystie::Identity.name));
    m_statusBar->Update();
    const Controls::Control editor = active.editor->Element();
    if (EditorHost().Child() != editor || m_settingsPage || m_comparePage)
    {
        // Choosing a tab also leaves other pages.
        ClosePages();
        EditorHost().Child(editor);
        Paint();
        active.editor->Focus();
    }
    if (m_followBar)
    {
        m_followBar->Update();
        UpdateSwatches();
    }
    UpdateStartPage();
    UpdatePreview();
    m_services.search.Check();
    ReportMissingWrap();
}

void MainWindow::TogglePreview()
{
    m_services.preview.Toggle();
    UpdatePreview();
    m_statusBar->Update();
}

void MainWindow::ShowPreview(tystie::PreviewPlace place)
{
    m_services.preview.Show(place);
    UpdatePreview();
    m_statusBar->Update();
}

void MainWindow::ShowText()
{
    if (m_previewPlace == tystie::PreviewPlace::Alone)
    {
        ShowPreview(tystie::PreviewPlace::Beside);
    }
}

void MainWindow::UpdatePreview()
{
    using tystie::PreviewPlace;
    const PreviewPlace place = m_services.preview.Place();
    if (place != m_previewPlace)
    {
        const bool wasTextVisible = m_previewPlace != PreviewPlace::Alone;
        const bool isTextVisible = place != PreviewPlace::Alone;
        m_previewPlace = place;
        const bool isVisible = place != PreviewPlace::Hidden;
        m_panes->IsSplit(place == PreviewPlace::Beside);
        const Visibility textVisibility = isTextVisible ? Visibility::Visible : Visibility::Collapsed;
        for (const Controls::Border& host : {EditorHost(), SwatchesHost(), MarksHost()})
        {
            host.Visibility(textVisibility);
        }
        if (isVisible && !m_preview)
        {
            m_preview = std::make_unique<tystie::MarkdownView>(
                m_services.preview, m_services.previewPictures, m_services.documents,
                WindowSurface().XamlRoot(),
                [&documents = m_services.documents](const std::wstring& path) {
                    documents.Open({.files = {path}});
                },
                m_services.scrolling, m_services.icons, m_services.errors);
            TextAndPreview().Children().Append(m_preview->Element());
            m_preview->Paint(ReadPalette());
        }
        else if (!isVisible)
        {
            uint32_t index = 0;
            WI_VERIFY(TextAndPreview().Children().IndexOf(m_preview->Element(), index));
            TextAndPreview().Children().RemoveAt(index);
            m_preview.reset();
        }
        if (m_preview)
        {
            Controls::Grid::SetColumn(m_preview->Element(),
                                      isTextVisible ? slipway::SplitPanes::Right : slipway::SplitPanes::Left);
        }
        // The text needs its size before anything can follow it.
        TextAndPreview().UpdateLayout();
        if (m_preview)
        {
            m_preview->FollowsText(isTextVisible);
        }
        if (!isTextVisible)
        {
            m_preview->Focus();
        }
        else if (!wasTextVisible)
        {
            m_services.documents.Active().editor->Focus();
        }
    }
    m_services.preview.Check();
}

void MainWindow::UpdateStartPage()
{
    const auto& documents = m_services.documents.All().All();
    const bool isVisible = documents.size() == 1 && documents.front()->IsUntouched();
    if (isVisible == (StartHost().Child() != nullptr))
    {
        return;
    }
    if (!isVisible)
    {
        StartHost().Child(nullptr);
        return;
    }
    const tystie::Texts& texts = tystie::CurrentTexts();
    StartHost().Child(slipway::CreateStartPage(
        {.logo = Icon::Tystie,
         .title = tystie::Identity.name,
         .hint = texts.startHint(),
         .actions = {{texts.open(),
                      [weakSelf = get_weak()] {
                          if (const auto self = weakSelf.get())
                          {
                              self->OpenFiles();
                          }
                      }}},
         .recentTitle = texts.recentFiles(),
         .fileIcon = Icon::Text,
         .recentFiles = m_services.recentFiles.All(),
         .openRecent = [&documents = m_services.documents](
                           const std::wstring& path) { documents.Open({.files = {path}}); }},
        m_services.icons, m_services.errors));
}

void MainWindow::ReportMissingWrap()
{
    const bool isUnwrapped = m_services.documents.Active().editor->IsWrappingLeftOut();
    if (isUnwrapped && !m_isUnwrapped)
    {
        m_services.notices.Show(tystie::CurrentTexts().largeFile());
    }
    m_isUnwrapped = isUnwrapped;
}

tystie::SyntaxPalette MainWindow::ReadPalette()
{
    const bool isDark = WindowSurface().ActualTheme() == ElementTheme::Dark;
    return tystie::ReadSyntaxPalette(m_services.themes, isDark, tystie::AssetDirectory() / L"syntax");
}

void MainWindow::Paint()
{
    const tystie::SyntaxPalette palette = ReadPalette();
    const tystie::ViewSettings& view = m_services.settings.Current().view;
    const tystie::Document& document = m_services.documents.Active();
    document.editor->Show(palette);
    document.editor->Show(view);
    if (m_comparePage)
    {
        m_comparePage->Paint(palette, view.zoom);
    }
    if (m_preview)
    {
        m_preview->Paint(palette);
    }
}

void MainWindow::OpenFiles()
{
    m_services.chooser.ChooseFiles(
        {}, [&documents = m_services.documents](const auto& paths) { documents.Open({.files = paths}); });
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
                self->ShowText();
                const tystie::Document& document = self->m_services.documents.Active();
                document.editor->GoToLine(line);
                document.editor->Focus();
            }
        },
        m_services.dialogs, m_services.errors);
}

} // namespace winrt::Tystie::implementation
