#include "pch.h"
#include "Views/SettingsPage.h"

#include "Language/Texts.h"
#include "Languages/OfferedFiles.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway.Core/Platform/WindowsShell.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/SwitchButton.h"
#include "Slipway/Settings/CommonCards.h"
#include "Slipway/Settings/ShortcutsCard.h"
#include "Slipway/Settings/Slipway.AppearanceView.xaml.h"
#include "Themes/Icons.h"

namespace tystie
{

SettingsPage::SettingsPage(Services& services, const slipway::WindowCommands& commands, Actions actions)
    : m_services{services}, m_commands{commands}, m_actions{std::move(actions)},
      m_page{winrt::make_self<TopicsPage>(slipway::CurrentTexts().settings(), services.scrolling,
                                          services.icons, services.errors, m_actions.close)}
{
    AddTopics();
    m_updatesChanged = m_services.updates.Changed(
        [this] { m_services.errors.Guard(L"Updates", [&] { m_page->Update(); }); });
}

SettingsPage::~SettingsPage()
{
    m_services.updates.Changed(m_updatesChanged);
}

winrt::Microsoft::UI::Xaml::FrameworkElement SettingsPage::Element() const
{
    return *m_page;
}

void SettingsPage::OpenLanguage()
{
    m_page->Open(m_language);
}

void SettingsPage::AddTopics()
{
    const slipway::Texts& texts = slipway::CurrentTexts();
    m_page->AddTopic(texts.appearance(), Icon::Look, [this] { ShowAppearance(); });
    m_page->AddTopic(CurrentTexts().editorSettings(), Icon::View, [this] { ShowEditor(); });
    m_page->AddTopic(texts.mouseAndKeyboard(), Icon::Mouse, [this] {
        slipway::AddScrollingCard(*m_page, m_services.sections, m_services.scrolling, m_services.errors);
        slipway::AddShortcutsCard(
            *m_page, m_services.sections, [this] { return m_commands.All(); }, {}, m_services.shortcuts,
            m_services.icons, m_services.errors);
    });
    m_language = m_page->AddTopic(texts.language(), Icon::Language, [this] {
        slipway::AddLanguageCard(*m_page, m_services.sections, m_services.settings, m_services.icons,
                                 m_services.errors, m_actions.changeLanguage);
    });
    m_page->AddTopic(texts.about(Identity.name).c_str(), Icon::Update, [this] { ShowAbout(); });
    m_page->OpenLast(m_services.settingsPlace);
}

void SettingsPage::ShowAppearance()
{
    m_page->Page().Children().Append(winrt::make<winrt::Slipway::implementation::AppearanceView>(
        m_services.themes, m_services.background, m_services.chooser,
        [] { slipway::OpenWithWindows(L"ms-settings:colors"); }, m_services.sections, m_services.icons,
        m_services.errors));
}

void SettingsPage::ShowEditor()
{
    const Texts& texts = CurrentTexts();
    UserSettings& settings = m_services.settings;
    const auto view = slipway::AddCard(m_page->Page(), m_services.sections, texts.view(), L"settings.view");
    const auto addSwitchTo = [&](const winrt::Microsoft::UI::Xaml::Controls::StackPanel& card,
                                 const wchar_t* name, bool ViewSettings::* value) {
        card.Children().Append(slipway::CreateSwitchButton(
            name, settings.Current().view.*value, m_services.errors, [&settings, value](bool isOn) {
                settings.Change([&](Settings& all) { all.view.*value = isOn; });
            }));
    };
    const auto addSwitch = [&](const wchar_t* name, bool ViewSettings::* value) {
        addSwitchTo(view, name, value);
    };
    addSwitch(texts.lineNumbers(), &ViewSettings::showsLineNumbers);
    addSwitch(texts.folding(), &ViewSettings::folds);
    addSwitch(texts.matchBraces(), &ViewSettings::matchesBraces);
    addSwitch(texts.showWhitespace(), &ViewSettings::showsWhitespace);
    addSwitch(texts.indentGuides(), &ViewSettings::showsIndentation);
    addSwitch(texts.colorCodes(), &ViewSettings::showsColors);
    addSwitch(texts.wordWrap(), &ViewSettings::wraps);
    const auto preview =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.preview(), L"settings.preview");
    addSwitchTo(preview, texts.copyButtons(), &ViewSettings::showsCopyButtons);
    addSwitchTo(preview, texts.tickTasks(), &ViewSettings::ticksTasks);
    addSwitchTo(preview, texts.loadPictures(), &ViewSettings::loadsPictures);
    slipway::AddHint(preview, texts.loadPicturesHint());
    const auto recovery =
        slipway::AddCard(m_page->Page(), m_services.sections, texts.recovery(), L"settings.recovery");
    slipway::AddHint(recovery, texts.recoveryHint());
}

void SettingsPage::ShowAbout()
{
    slipway::AddAboutCard(
        *m_page, m_services.sections,
        {.program = Identity,
         .version = Version,
         .author = L"xcruell",
         .logo = Icon::Tystie,
         .credits = CurrentTexts().credits(),
         .openLicenses =
             [] { slipway::OpenWithWindows((slipway::ProgramDirectory() / L"licenses").wstring()); }},
        m_services.icons, m_services.errors);
    slipway::AddFileTypesCard(*m_page, m_services.sections, Identity, m_services.OfferedFiles(),
                              m_services.errors);
    slipway::AddOtherProgramsCard(*m_page, m_services.sections, Identity, m_services.errors);
    slipway::AddUpdateCard(*m_page, m_services.sections, m_services.updates, m_services.dialogs,
                           m_services.scrolling, m_services.errors, m_actions.closeWindow);
}

} // namespace tystie
