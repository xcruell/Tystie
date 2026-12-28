#include "pch.h"
#include "Views/FolderSearchPanel.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using slipway::ThemeResource;
using ElementStyle = winrt::Microsoft::UI::Xaml::Style;

namespace
{

constexpr const wchar_t* ErrorContext = L"Folder search";

// Lets a function create the visible rows. The repeater forgets those that leave the view.
struct RowFactory : winrt::implements<RowFactory, IElementFactory>
{
    explicit RowFactory(std::function<UIElement(size_t)> create) : m_create{std::move(create)} {}

    UIElement GetElement(ElementFactoryGetArgs const& args) const
    {
        return m_create(winrt::unbox_value<uint32_t>(args.Data()));
    }
    static void RecycleElement(ElementFactoryRecycleArgs const&) {}

private:
    std::function<UIElement(size_t)> m_create;
};

void AddColumns(Grid const& grid, std::initializer_list<GridUnitType> widths)
{
    for (const GridUnitType unit : widths)
    {
        ColumnDefinition column;
        column.Width({1, unit});
        grid.ColumnDefinitions().Append(column);
    }
}

void AddAt(Grid const& grid, FrameworkElement const& element, int column)
{
    Grid::SetColumn(element, column);
    grid.Children().Append(element);
}

} // namespace

FolderSearchPanel::FolderSearchPanel(FolderSearchViewModel& search, std::function<void()> focusEditor,
                                     const Environment& environment)
    : m_search{search}, m_focusEditor{std::move(focusEditor)}, m_environment{environment},
      m_controls{ErrorContext, environment.icons, environment.errors}
{
    m_panel.Style(ThemeResource<ElementStyle>(L"FolderSearchStyle"));
    for (const GridUnitType unit : {GridUnitType::Auto, GridUnitType::Star})
    {
        RowDefinition row;
        row.Height({1, unit});
        m_panel.RowDefinitions().Append(row);
    }
    m_panel.Children().Append(CreateFields());
    m_rows.ItemsSource(m_indexes);
    m_rows.ItemTemplate(winrt::make<RowFactory>([this](size_t index) { return CreateRow(index); }));
    const ScrollView scroller;
    scroller.Content(m_rows);
    environment.scrolling.Enable(scroller);
    Grid::SetRow(scroller, 1);
    m_panel.Children().Append(scroller);
    m_panel.Visibility(Visibility::Collapsed);
    m_controls.CloseWithEscape(m_panel, [this] { Close(); });
    m_search.Connect({.changed = [this] { Update(); },
                      .cleared = [this] { m_indexes.Clear(); },
                      .added = [this] { ShowNewRows(); }});
    ShowNewRows();
    Update();
}

FolderSearchPanel::~FolderSearchPanel()
{
    m_search.Disconnect();
}

FrameworkElement FolderSearchPanel::Element() const
{
    return m_panel;
}

UIElement FolderSearchPanel::CreateFields()
{
    const Texts& texts = CurrentTexts();
    const auto start = [this](bool) {
        m_search.Stop();
        m_search.Clear();
        StartOrStop();
    };
    m_text = m_controls.CreateField(texts.find(), start);
    m_case = m_controls.CreateCaseOption([](bool) {});
    m_words = m_controls.CreateWordOption([](bool) {});
    m_pattern = m_controls.CreatePatternOption([](bool) {});
    m_folder = m_controls.CreateField(texts.folder(), start);
    m_filter = m_controls.CreateField(texts.fileTypes(), start);
    m_filter.PlaceholderText(texts.fileTypesHint());
    m_filter.Width(ThemeResource<double>(L"FileTypesWidth"));
    ToolTipService::SetToolTip(m_filter, winrt::box_value(texts.fileTypes()));
    m_start = m_controls.CreateTextButton(texts.find(), [this] { StartOrStop(); });
    m_replacement = m_controls.CreateField(texts.replaceWith(), [](bool) {});
    m_replace = m_controls.CreateTextButton(texts.replace(), [this] { AskAboutReplacing(); });
    m_summary = slipway::CreateText({}, L"FindCountStyle");
    m_summary.TextTrimming(TextTrimming::CharacterEllipsis);

    const auto rowOf = [](std::initializer_list<UIElement> elements) {
        const SearchControls::Panel row = SearchControls::CreateRow();
        for (UIElement const& element : elements)
        {
            row.Children().Append(element);
        }
        return row;
    };
    const Grid first;
    AddColumns(first, {GridUnitType::Star, GridUnitType::Auto});
    AddAt(first,
          rowOf({m_text, m_case, m_words, m_pattern, m_folder,
                 m_controls.CreateIconButton(Icon::Folder, texts.chooseFolder(), [this] { ChooseFolder(); }),
                 m_filter, m_start}),
          0);
    AddAt(first, m_controls.CreateCloseButton([this] { Close(); }), 1);
    const Grid second;
    AddColumns(second, {GridUnitType::Auto, GridUnitType::Star});
    AddAt(second, rowOf({m_replacement, m_replace}), 0);
    AddAt(second, m_summary, 1);
    const SearchControls::Panel fields;
    fields.Style(ThemeResource<ElementStyle>(L"FindBarStyle"));
    fields.Children().Append(first);
    fields.Children().Append(second);
    return fields;
}

void FolderSearchPanel::Show(const std::wstring& text, const std::wstring& folder)
{
    if (!text.empty())
    {
        m_text.Text(m_pattern.IsChecked().Value()
                        ? slipway::FromUtf8(EscapePattern(slipway::ToUtf8(text))).value()
                        : text);
    }
    if (m_folder.Text().empty())
    {
        m_folder.Text(folder);
    }
    m_panel.Visibility(Visibility::Visible);
    m_panel.UpdateLayout();
    m_text.Focus(FocusState::Programmatic);
    m_text.SelectAll();
}

void FolderSearchPanel::Close()
{
    m_search.Clear();
    m_panel.Visibility(Visibility::Collapsed);
    m_focusEditor();
}

void FolderSearchPanel::ChooseFolder()
{
    m_environment.chooser.Choose(slipway::ChoiceKind::Folder,
                                 [this, isAlive = std::weak_ptr{m_isAlive}, &errors = m_environment.errors,
                                  dispatcher = m_panel.DispatcherQueue()](const std::wstring& path) {
                                     slipway::PostToUiThread(dispatcher, [this, isAlive, &errors, path] {
                                         errors.Guard(ErrorContext, [&] {
                                             if (isAlive.lock())
                                             {
                                                 m_folder.Text(path);
                                             }
                                         });
                                     });
                                 });
}

void FolderSearchPanel::StartOrStop()
{
    if (m_search.IsRunning())
    {
        m_search.Stop();
        return;
    }
    if (m_folder.Text().empty())
    {
        ChooseFolder();
        return;
    }
    m_search.Search(std::wstring{m_folder.Text()},
                    {.text = slipway::ToUtf8(m_text.Text()),
                     .matchesCase = m_case.IsChecked().Value(),
                     .matchesWholeWords = m_words.IsChecked().Value(),
                     .isPattern = m_pattern.IsChecked().Value()},
                    std::wstring{m_filter.Text()});
}

void FolderSearchPanel::AskAboutReplacing()
{
    const Texts& texts = CurrentTexts();
    const FolderSearchViewModel::Chosen chosen = m_search.CountChosen();
    const ContentDialog dialog = slipway::BuildDialog(
        m_panel, texts.replace(),
        slipway::CreateText(texts.replaceQuestion(chosen.matches, chosen.files), L"FormTextStyle"));
    dialog.PrimaryButtonText(texts.replace());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    slipway::StartAtCloseButton(dialog);
    m_environment.dialogs.Show(dialog,
                               [this, isAlive = std::weak_ptr{m_isAlive}](ContentDialogResult answer) {
                                   if (isAlive.lock() && answer == ContentDialogResult::Primary)
                                   {
                                       m_search.ReplaceChosen(slipway::ToUtf8(m_replacement.Text()));
                                   }
                               });
}

void FolderSearchPanel::Update()
{
    const Texts& texts = CurrentTexts();
    const bool isRunning = m_search.IsRunning();
    m_start.Content(winrt::box_value(isRunning ? texts.stop() : texts.find()));
    const FolderSearchViewModel::Chosen chosen = m_search.CountChosen();
    m_replace.Content(winrt::box_value(texts.replaceChosen(chosen.matches)));
    m_replace.IsEnabled(!isRunning && chosen.matches > 0);
    m_summary.Text(m_search.Summary());
}

void FolderSearchPanel::UpdateMarks() const
{
    for (uint32_t index = 0; index < m_indexes.Size(); ++index)
    {
        // Only the visible ones have an element.
        if (const auto element = m_rows.TryGetElement(static_cast<int32_t>(index)).try_as<Grid>())
        {
            element.Children().GetAt(0).as<SearchControls::ToggleButton>().IsChecked(
                m_search.IsChosen(m_search.Rows()[index]));
        }
    }
}

void FolderSearchPanel::ShowNewRows()
{
    for (auto index = m_indexes.Size(); index < m_search.Rows().size(); ++index)
    {
        m_indexes.Append(winrt::box_value(index));
    }
}

SearchControls::ToggleButton FolderSearchPanel::CreateMark(size_t index, const std::wstring& name)
{
    const SearchControls::ToggleButton mark;
    mark.Style(ThemeResource<ElementStyle>(L"MarkStyle"));
    mark.IsChecked(m_search.IsChosen(m_search.Rows()[index]));
    Automation::AutomationProperties::SetName(mark, name);
    mark.Click([this, index](auto const& sender, auto&&) {
        m_environment.errors.Guard(ErrorContext, [&] {
            m_search.Choose(m_search.Rows().at(index),
                            sender.template as<SearchControls::ToggleButton>().IsChecked().Value());
            // Those of a file and of its matches depend on each other.
            UpdateMarks();
        });
    });
    return mark;
}

UIElement FolderSearchPanel::CreateRow(size_t index)
{
    const FolderSearchViewModel::Row row = m_search.Rows().at(index);
    if (!row.message.empty())
    {
        const TextBlock message = slipway::CreateText(row.message, L"ResultMessageStyle");
        ToolTipService::SetToolTip(message, winrt::box_value(row.message));
        return message;
    }
    const FileMatches& file = m_search.File(row);
    const Grid content;
    const Grid line;
    std::wstring name;
    AddColumns(line, {GridUnitType::Auto, GridUnitType::Star});
    if (row.match)
    {
        const FoundMatch& match = file.matches.at(*row.match);
        name = std::format(L"{}: {}{}{}", match.line, match.before, match.match, match.after);
        const TextBlock number = slipway::CreateText(std::to_wstring(match.line), L"ResultLineStyle");
        AddAt(line, number, 0);
        const TextBlock text = slipway::CreateText({}, L"ResultTextStyle");
        const auto addPart = [&text](const std::wstring& part) {
            const Documents::Run run;
            run.Text(part);
            text.Inlines().Append(run);
            return run;
        };
        addPart(match.before);
        const Documents::Run found = addPart(match.match);
        found.FontWeight(winrt::Microsoft::UI::Text::FontWeights::Bold());
        // A part of a text cannot have a style. Looked up by code, the color would be the one of Windows and
        // not of the window, which can be dark while Windows is light.
        const TextBlock sample = slipway::CreateText({}, L"ResultMatchStyle");
        AddAt(line, sample, 1);
        Data::Binding color;
        color.Source(sample);
        color.Path(PropertyPath{L"Foreground"});
        Data::BindingOperations::SetBinding(found, Documents::TextElement::ForegroundProperty(), color);
        addPart(match.after);
        AddAt(line, text, 1);
    }
    else
    {
        name = file.path;
        AddAt(line, slipway::CreateText(slipway::NameIn(file.path), L"ResultFileStyle"), 0);
        AddAt(
            line,
            slipway::CreateText(std::format(L"{}   {}", file.matches.size(), file.path), L"ResultPathStyle"),
            1);
    }
    const Button button;
    button.Style(ThemeResource<ElementStyle>(L"ResultButtonStyle"));
    button.Content(line);
    Automation::AutomationProperties::SetName(button, name);
    button.Click([this, row](auto&&, auto&&) {
        m_environment.errors.Guard(ErrorContext, [&] { m_search.Open(row); });
    });
    AddColumns(content, {GridUnitType::Auto, GridUnitType::Star});
    AddAt(content, CreateMark(index, name), 0);
    AddAt(content, button, 1);
    return content;
}

} // namespace tystie
