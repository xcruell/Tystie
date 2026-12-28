#include "pch.h"
#include "Views/FindBar.h"

#include "Language/Texts.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Find bar";

} // namespace

FindBar::FindBar(SearchViewModel& search, std::function<void()> focusEditor, slipway::IconProvider& icons,
                 slipway::ErrorReporter& errors)
    : m_search{search}, m_focusEditor{std::move(focusEditor)}, m_errors{errors},
      m_controls{ErrorContext, icons, errors}
{
    const Texts& texts = CurrentTexts();
    m_text = m_controls.CreateField(texts.find(), [this](bool isShiftDown) {
        isShiftDown ? m_search.SelectPrevious() : m_search.SelectNext();
    });
    m_text.TextChanged([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { ChangeQuery(); }); });
    m_case = m_controls.CreateCaseOption([this](bool) { ChangeQuery(); });
    m_words = m_controls.CreateWordOption([this](bool) { ChangeQuery(); });
    m_pattern = m_controls.CreatePatternOption([this](bool) { ChangeQuery(); });
    m_selection = m_controls.CreateOption(Icon::SelectAll, texts.inSelection(), [this](bool isOn) {
        m_search.IsInSelection(isOn);
        Update();
    });
    m_count = slipway::CreateText({}, L"FindCountStyle");
    Automation::AutomationProperties::SetLiveSetting(m_count,
                                                     Automation::Peers::AutomationLiveSetting::Polite);
    m_problem = slipway::CreateText({}, L"FindProblemStyle");
    Automation::AutomationProperties::SetLiveSetting(m_problem,
                                                     Automation::Peers::AutomationLiveSetting::Polite);
    m_replacement =
        m_controls.CreateField(texts.replaceWith(), [this](bool) { m_search.Replace(Replacement()); });

    const SearchControls::Panel findRow = SearchControls::CreateRow();
    const auto addAll = [](SearchControls::Panel const& row, std::initializer_list<UIElement> elements) {
        for (UIElement const& element : elements)
        {
            row.Children().Append(element);
        }
    };
    addAll(findRow,
           {m_text, m_case, m_words, m_pattern, m_selection,
            m_controls.CreateIconButton(Icon::Previous, texts.findPrevious(),
                                        [this] { m_search.SelectPrevious(); }),
            m_controls.CreateIconButton(Icon::Next, texts.findNext(), [this] { m_search.SelectNext(); }),
            m_count, m_controls.CreateCloseButton([this] { Close(); })});
    addAll(m_replaceRow,
           {m_replacement,
            m_controls.CreateTextButton(texts.replace(), [this] { m_search.Replace(Replacement()); }),
            m_controls.CreateTextButton(texts.replaceAll(), [this] { m_search.ReplaceAll(Replacement()); })});
    m_bar.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"FindBarStyle"));
    addAll(m_bar, {findRow, m_replaceRow, m_problem});
    m_controls.CloseWithEscape(m_bar, [this] { Close(); });
    Update();
}

FrameworkElement FindBar::Element() const
{
    return m_bar;
}

void FindBar::Show(bool canReplace)
{
    m_search.Open();
    m_replaceRow.Visibility(canReplace ? Visibility::Visible : Visibility::Collapsed);
    m_text.Text(slipway::FromUtf8(m_search.Query().text).value());
    Update();
    // An element that was just made visible cannot have the focus before its first layout.
    m_bar.UpdateLayout();
    m_text.Focus(FocusState::Programmatic);
    m_text.SelectAll();
}

void FindBar::Close()
{
    m_search.Close();
    m_focusEditor();
}

std::string FindBar::Replacement() const
{
    return slipway::ToUtf8(m_replacement.Text());
}

void FindBar::ChangeQuery()
{
    m_search.Query({.text = slipway::ToUtf8(m_text.Text()),
                    .matchesCase = m_case.IsChecked().Value(),
                    .matchesWholeWords = m_words.IsChecked().Value(),
                    .isPattern = m_pattern.IsChecked().Value()});
}

void FindBar::Update()
{
    m_bar.Visibility(m_search.IsOpen() ? Visibility::Visible : Visibility::Collapsed);
    m_selection.IsChecked(m_search.IsInSelection());
    const auto& found = m_search.Found();
    const Texts& texts = CurrentTexts();
    const std::optional<SearchProblem>& problem = m_search.Problem();
    m_problem.Visibility(problem ? Visibility::Visible : Visibility::Collapsed);
    m_problem.Text(problem ? problem->Message() : std::wstring{});
    std::wstring count;
    if (found && !problem && !m_search.Query().text.empty())
    {
        const std::optional<size_t> selected = m_search.Selected();
        count = found->empty() ? std::wstring{texts.noMatches()}
                               : texts.matchOf(selected ? std::to_wstring(*selected + 1) : L"\u2013",
                                               std::to_wstring(found->size()));
    }
    if (m_count.Text() != count)
    {
        m_count.Text(count);
    }
}

} // namespace tystie
