#include "pch.h"
#include "Views/ComparePage.h"

#include "Language/Texts.h"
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

LineNote NoteFor(RowKind kind, std::optional<size_t> line, bool isLeft)
{
    if (!line)
    {
        return {{}, LineTint::Missing};
    }
    // Not only the color says what has happened.
    const std::string number = std::to_string(*line + 1);
    switch (kind)
    {
    case RowKind::Same:
        return {number + "  ", LineTint::None};
    case RowKind::Changed:
        return {number + " ~", LineTint::Changed};
    case RowKind::Removed:
    case RowKind::Added:
    case RowKind::Replaced:
        return isLeft ? LineNote{number + " -", LineTint::Removed} : LineNote{number + " +", LineTint::Added};
    }
    FAIL_FAST();
}

void ShowSide(EditorView& editor, const ComparedSide& side, const std::vector<ComparedRow>& rows, bool isLeft)
{
    std::vector<LineNote> notes;
    notes.reserve(rows.size());
    for (const ComparedRow& row : rows)
    {
        notes.push_back(NoteFor(row.kind, isLeft ? row.left : row.right, isLeft));
    }
    editor.Lock(false);
    editor.Text(side.text);
    editor.Annotate(std::move(notes), side.differences);
    editor.Lock(true);
}

} // namespace

ComparePage::ComparePage(CompareViewModel& compare, XamlRoot const& root, std::function<void()> close,
                         slipway::IconProvider& icons, slipway::ErrorReporter& errors)
    : m_compare{compare}, m_controls{L"Comparison", icons, errors}, m_left{root, errors},
      m_right{root, errors}
{
    m_page.Style(ThemeResource<ElementStyle>(L"ComparePageStyle"));
    for (int column = 0; column < 2; ++column)
    {
        m_page.ColumnDefinitions().Append(ColumnDefinition{});
    }
    for (const GridUnitType unit : {GridUnitType::Auto, GridUnitType::Auto, GridUnitType::Star})
    {
        RowDefinition row;
        row.Height({1, unit});
        m_page.RowDefinitions().Append(row);
    }
    const FrameworkElement header = CreateHeader(std::move(close));
    Grid::SetColumnSpan(header, 2);
    m_page.Children().Append(header);
    AddSide(m_left, m_right, compare.Left().name, compare.Left().language, 0);
    AddSide(m_right, m_left, compare.Right().name, compare.Right().language, 1);
    Grid::SetRow(m_marks.Element(), 2);
    Grid::SetColumn(m_marks.Element(), 1);
    m_page.Children().Append(m_marks.Element());
    m_compare.Connect([this] { Update(); });
    if (m_compare.Result())
    {
        Update();
    }
}

ComparePage::~ComparePage()
{
    m_compare.Disconnect();
}

FrameworkElement ComparePage::Element() const
{
    return m_page;
}

FrameworkElement ComparePage::CreateHeader(std::function<void()> close)
{
    const Texts& texts = CurrentTexts();
    const SearchControls::Panel row = SearchControls::CreateRow();
    m_spaces = m_controls.CreateLetterOption(L"a b", texts.ignoreSpaces(), [this](bool) { ChangeOptions(); });
    m_lineEndings = m_controls.CreateLetterOption(L"\u00B6", texts.ignoreLineEndings(),
                                                  [this](bool) { ChangeOptions(); });
    m_spaces.IsChecked(m_compare.Options().ignoresSpaces);
    m_lineEndings.IsChecked(m_compare.Options().ignoresLineEndings);
    m_count = slipway::CreateText({}, L"FindCountStyle");
    Automation::AutomationProperties::SetLiveSetting(m_count,
                                                     Automation::Peers::AutomationLiveSetting::Polite);
    for (UIElement const& element : std::initializer_list<UIElement>{
             m_controls.CreateIconButton(Icon::Previous, texts.previousDifference(), [this] { GoTo(false); }),
             m_controls.CreateIconButton(Icon::Next, texts.nextDifference(), [this] { GoTo(true); }),
             m_spaces, m_lineEndings, m_count, m_controls.CreateCloseButton(close)})
    {
        row.Children().Append(element);
    }
    m_controls.CloseWithEscape(m_page, close);
    row.Style(ThemeResource<ElementStyle>(L"FollowBarStyle"));
    return row;
}

void ComparePage::AddSide(EditorView& editor, EditorView& other, const std::wstring& name,
                          const LanguageDefinition* language, int column)
{
    const TextBlock heading = slipway::CreateText(name, L"CompareHeadingStyle");
    Grid::SetRow(heading, 1);
    Grid::SetColumn(heading, column);
    m_page.Children().Append(heading);
    Automation::AutomationProperties::SetName(editor.Element(), name);
    Grid::SetRow(editor.Element(), 2);
    Grid::SetColumn(editor.Element(), column);
    m_page.Children().Append(editor.Element());
    editor.Language(language);
    editor.Connect({.scrolled = [&editor, &other] { other.ScrollTo(editor.Scrolled()); }});
}

void ComparePage::Paint(const SyntaxPalette& colors, int zoom)
{
    for (EditorView* editor : {&m_left, &m_right})
    {
        editor->Show(colors);
        // Wrapped or folded lines would not be beside each other any more.
        editor->Show(ViewSettings{.folds = false, .matchesBraces = false, .wraps = false, .zoom = zoom});
    }
}

void ComparePage::Update()
{
    const Comparison& result = *m_compare.Result();
    ShowSide(m_left, result.left, result.rows, true);
    ShowSide(m_right, result.right, result.rows, false);
    const Texts& texts = CurrentTexts();
    m_count.Text(result.differences.empty() ? std::wstring{texts.noDifferences()}
                                            : texts.differences(result.differences.size()));
    std::vector<TextRange> places;
    for (const size_t row : result.differences)
    {
        places.push_back({m_right.StartOfLine(row), 0});
    }
    m_marks.Show(m_right.PlacesOf(places, MatchMarks::Most));
    m_current.reset();
    if (!result.differences.empty())
    {
        GoTo(true);
    }
}

void ComparePage::ChangeOptions()
{
    m_compare.Options({.ignoresSpaces = m_spaces.IsChecked().Value(),
                       .ignoresLineEndings = m_lineEndings.IsChecked().Value()});
}

void ComparePage::GoTo(bool isNext)
{
    const std::shared_ptr<const Comparison> result = m_compare.Result();
    if (!result || result->differences.empty())
    {
        return;
    }
    const size_t count = result->differences.size();
    const size_t step = isNext ? 1 : count - 1;
    m_current = m_current ? (*m_current + step) % count : isNext ? 0 : count - 1;
    const size_t row = result->differences[*m_current];
    m_left.Select({m_left.StartOfLine(row), 0});
    m_right.Select({m_right.StartOfLine(row), 0});
}

} // namespace tystie
