#include "pch.h"
#include "Views/StatusBar.h"

#include "Documents/EncodingNames.h"
#include "Language/Texts.h"
#include "Slipway/Controls/CommandMenu.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

// The letters are the same in all languages.
const wchar_t* NameOf(LineEnding ending)
{
    switch (ending)
    {
    case LineEnding::Windows:
        return L"CRLF (Windows)";
    case LineEnding::Unix:
        return L"LF (Unix)";
    case LineEnding::ClassicMac:
        return L"CR (Mac OS 9)";
    }
    FAIL_FAST();
}

slipway::Command CreateOption(std::wstring name, bool isChecked, std::function<void()> choose)
{
    slipway::Command command;
    command.name = std::move(name);
    command.canExecute = [] { return true; };
    command.execute = std::move(choose);
    command.isChecked = [isChecked] { return isChecked; };
    return command;
}

} // namespace

StatusBar::StatusBar(DocumentsViewModel& documents, const PreviewViewModel& preview, const ViewSettings& view,
                     Actions actions, slipway::IconProvider& icons, slipway::ErrorReporter& errors)
    : m_documents{documents}, m_preview{preview}, m_view{view}, m_icons{icons}, m_errors{errors}
{
    m_bar.Height(slipway::ThemeResource<double>(L"StatusBarHeight"));
    for (const auto& [width, unit] : {std::pair{0.0, GridUnitType::Auto}, std::pair{1.0, GridUnitType::Star},
                                      std::pair{0.0, GridUnitType::Auto}, std::pair{0.0, GridUnitType::Auto},
                                      std::pair{0.0, GridUnitType::Auto}, std::pair{0.0, GridUnitType::Auto},
                                      std::pair{0.0, GridUnitType::Auto}})
    {
        ColumnDefinition column;
        column.Width({width, unit});
        m_bar.ColumnDefinitions().Append(column);
    }
    const Texts& texts = CurrentTexts();
    m_place = AddField(0, texts.goToLine(), std::move(actions.goToLine));
    m_showPreview = std::move(actions.showPreview);
    m_previewPlace = AddField(2, texts.preview(), [this] { ShowPreviewPlaces(); });
    m_wrapSwitch = AddField(3, texts.wordWrap(), std::move(actions.toggleWrap));
    m_language = AddField(4, texts.language(), [this] { ShowLanguages(); });
    m_lineEnding = AddField(5, texts.lineEndings(), [this] { ShowLineEndings(); });
    m_encoding = AddField(6, texts.encoding(), [this] { ShowEncodings(); });
}

const Grid& StatusBar::Element() const noexcept
{
    return m_bar;
}

StatusBar::Field StatusBar::AddField(int column, const wchar_t* name, std::function<void()> click)
{
    Field field;
    field.text = slipway::CreateText({}, L"StatusTextStyle");
    field.button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"StatusButtonStyle"));
    field.button.Content(field.text);
    ToolTipService::SetToolTip(field.button, winrt::box_value(name));
    Automation::AutomationProperties::SetHelpText(field.button, name);
    field.button.Click([&errors = m_errors, click = std::move(click)](auto&&, auto&&) {
        errors.Guard(L"Status bar", click);
    });
    Grid::SetColumn(field.button, column);
    m_bar.Children().Append(field.button);
    return field;
}

void StatusBar::Show(const Field& field, std::wstring_view text)
{
    if (field.text.Text() != text)
    {
        field.text.Text(text);
        Automation::AutomationProperties::SetName(field.button, winrt::hstring{text});
    }
}

void StatusBar::Update()
{
    const Texts& texts = CurrentTexts();
    const Document& document = m_documents.Active();
    const CaretPlace caret = document.editor->Caret();
    std::wstring place = texts.place(caret.line, caret.column);
    if (caret.selectedCharacters > 0)
    {
        place += L"   " + texts.selected(caret.selectedCharacters);
    }
    Show(m_place, place);
    m_previewPlace.button.Visibility(m_preview.IsAvailable() ? Visibility::Visible : Visibility::Collapsed);
    const PreviewPlace previewPlace = m_preview.Place();
    Show(m_previewPlace,
         previewPlace == PreviewPlace::Alone
             ? std::wstring{texts.previewOnly()}
             : (previewPlace == PreviewPlace::Beside ? L"\u2713 " : L"") + std::wstring{texts.preview()});
    Show(m_wrapSwitch, (m_view.wraps ? L"\u2713 " : L"") + std::wstring{texts.wordWrap()});
    Show(m_language, document.language ? document.language->name : texts.plainText());
    const wchar_t* ending = NameOf(document.lineEnding);
    Show(m_lineEnding, document.hasMixedLineEndings ? texts.mixed(ending) : ending);
    Show(m_encoding, tystie::NameOf(document.encoding));
    m_lineEnding.button.IsEnabled(!document.isFollowed);
    m_encoding.button.IsEnabled(!document.isFollowed);
}

void StatusBar::ShowPreviewPlaces() const
{
    const Texts& texts = CurrentTexts();
    slipway::CommandMenu menu{m_icons, m_errors};
    for (const auto& [place, name] : {std::pair{PreviewPlace::Hidden, texts.textOnly()},
                                      std::pair{PreviewPlace::Beside, texts.textAndPreview()},
                                      std::pair{PreviewPlace::Alone, texts.previewOnly()}})
    {
        menu.Append(menu.CreateEntry(
            CreateOption(name, m_preview.Place() == place, [show = m_showPreview, place] { show(place); })));
    }
    menu.Show(m_previewPlace.button, std::nullopt);
}

void StatusBar::ShowLineEndings() const
{
    const Document& document = m_documents.Active();
    slipway::CommandMenu menu{m_icons, m_errors};
    for (const LineEnding ending : {LineEnding::Windows, LineEnding::Unix, LineEnding::ClassicMac})
    {
        menu.Append(menu.CreateEntry(
            CreateOption(NameOf(ending), !document.hasMixedLineEndings && document.lineEnding == ending,
                         [&documents = m_documents, ending] { documents.ConvertTo(ending); })));
    }
    menu.Show(m_lineEnding.button, std::nullopt);
}

void StatusBar::ShowLanguages() const
{
    const Document& document = m_documents.Active();
    slipway::CommandMenu menu{m_icons, m_errors};
    const auto add = [&](std::wstring name, const std::wstring& id) {
        menu.Append(
            menu.CreateEntry(CreateOption(std::move(name), document.chosenLanguage == id,
                                          [&documents = m_documents, id] { documents.ChooseLanguage(id); })));
    };
    const Texts& texts = CurrentTexts();
    add(texts.detectLanguage(), {});
    add(texts.plainText(), LanguageChoices::PlainText);
    menu.AddSeparator();
    for (const LanguageDefinition& language : m_documents.Languages().All())
    {
        add(language.name, language.id);
    }
    menu.Show(m_language.button, std::nullopt);
}

void StatusBar::ShowEncodings() const
{
    const Document& document = m_documents.Active();
    std::vector<std::vector<slipway::Command>> reopen(2);
    std::vector<std::vector<slipway::Command>> convert(2);
    for (const TextEncoding encoding : OfferedEncodings())
    {
        const bool isUnicode = encoding.codePage == TextEncoding::Utf8 ||
                               encoding.codePage == TextEncoding::Utf16LittleEndian ||
                               encoding.codePage == TextEncoding::Utf16BigEndian;
        const size_t group = isUnicode ? 0 : 1;
        convert[group].push_back(
            CreateOption(NameOf(encoding), document.encoding == encoding,
                         [&documents = m_documents, encoding] { documents.ConvertTo(encoding); }));
        // Whether there is a byte order mark is up to the file.
        if (encoding.codePage != TextEncoding::Utf8 || !encoding.hasByteOrderMark)
        {
            reopen[group].push_back(CreateOption(
                NameOf({encoding.codePage, false}), document.encoding.codePage == encoding.codePage,
                [&documents = m_documents, encoding] { documents.ReopenAs(encoding.codePage); }));
        }
    }
    const Texts& texts = CurrentTexts();
    slipway::CommandMenu menu{m_icons, m_errors};
    if (!document.path.empty())
    {
        menu.AddOptions(texts.reopenAs(), Icon::Open, reopen);
    }
    menu.AddOptions(texts.convertTo(), Icon::Encoding, convert);
    menu.Show(m_encoding.button, std::nullopt);
}

} // namespace tystie
