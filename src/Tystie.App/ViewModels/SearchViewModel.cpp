#include "pch.h"
#include "ViewModels/SearchViewModel.h"

#include "Language/Texts.h"
#include "ViewModels/Attempt.h"

namespace tystie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Search";
// Long enough for the next key.
constexpr std::chrono::milliseconds TypingPause{100};
// Whoever has selected more does not want to search for it.
constexpr size_t LongestTakenText = 1000;

} // namespace

SearchViewModel::SearchViewModel(DocumentsViewModel& documents, slipway::Notices& notices,
                                 slipway::ErrorReporter& errors)
    : m_documents{documents}, m_notices{notices}, m_errors{errors},
      m_timer{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer()},
      m_changed{[] {}}
{
    m_timer.Interval(TypingPause);
    m_timer.IsRepeating(false);
    m_timer.Tick([this](auto&&, auto&&) { SearchInBackground(); });
}

void SearchViewModel::Connect(std::function<void()> changed)
{
    m_changed = std::move(changed);
    Check();
}

void SearchViewModel::Disconnect()
{
    m_timer.Stop();
    m_stop.request_stop();
    m_changed = [] {};
}

void SearchViewModel::Open()
{
    const EditorView& editor = *m_documents.Active().editor;
    const TextRange selection = editor.Selection();
    const std::string text = editor.Text(selection.length <= LongestTakenText ? selection : TextRange{});
    const bool hasLines = selection.length > LongestTakenText || text.find_first_of("\r\n") != text.npos;
    m_isOpen = true;
    if (hasLines)
    {
        IsInSelection(true);
    }
    else if (!text.empty())
    {
        m_query.text = m_query.isPattern ? EscapePattern(text) : text;
    }
    m_origin = selection.start;
    SearchSoon();
    m_changed();
}

void SearchViewModel::Close()
{
    m_isOpen = false;
    m_isInSelection = false;
    m_timer.Stop();
    m_stop.request_stop();
    m_documents.Active().editor->Scope(std::nullopt);
    Forget();
    m_changed();
}

bool SearchViewModel::IsOpen() const noexcept
{
    return m_isOpen;
}

const SearchQuery& SearchViewModel::Query() const noexcept
{
    return m_query;
}

void SearchViewModel::Query(SearchQuery query)
{
    if (query == m_query)
    {
        return;
    }
    m_query = std::move(query);
    if (!m_origin)
    {
        m_origin = m_documents.Active().editor->Selection().start;
    }
    m_editor = nullptr;
    SearchSoon();
}

bool SearchViewModel::IsInSelection() const noexcept
{
    return m_isInSelection;
}

void SearchViewModel::IsInSelection(bool isInSelection)
{
    const EditorView& editor = *m_documents.Active().editor;
    const TextRange selection = editor.Selection();
    // Without a selection there would be nothing to search in.
    m_isInSelection = isInSelection && selection.length > 0;
    editor.Scope(m_isInSelection ? std::optional{selection} : std::nullopt);
    m_editor = nullptr;
    SearchSoon();
    m_changed();
}

const std::optional<SearchProblem>& SearchViewModel::Problem() const noexcept
{
    return m_problem;
}

const std::shared_ptr<const SearchViewModel::Matches>& SearchViewModel::Found() const noexcept
{
    return m_matches;
}

std::optional<size_t> SearchViewModel::Selected() const
{
    if (!m_matches || !IsUpToDate())
    {
        return std::nullopt;
    }
    const TextRange selection = m_documents.Active().editor->Selection();
    const auto found = std::ranges::lower_bound(*m_matches, selection.start, {}, &TextRange::start);
    return found != m_matches->end() && *found == selection
               ? std::optional{static_cast<size_t>(found - m_matches->begin())}
               : std::nullopt;
}

void SearchViewModel::SelectNext()
{
    WhenFound([this] {
        const TextRange selection = m_documents.Active().editor->Selection();
        // Behind an empty match, the same one would follow.
        SelectFirstFrom(Selected() ? std::max(selection.End(), selection.start + 1) : selection.start);
    });
}

void SearchViewModel::SelectPrevious()
{
    WhenFound([this] {
        if (m_matches->empty())
        {
            return;
        }
        const EditorView& editor = *m_documents.Active().editor;
        const auto next =
            std::ranges::lower_bound(*m_matches, editor.Selection().start, {}, &TextRange::start);
        editor.Select(next == m_matches->begin() ? m_matches->back() : *std::prev(next));
        m_changed();
    });
}

void SearchViewModel::WhenFound(std::function<void()> action)
{
    m_origin.reset();
    if (IsUpToDate())
    {
        action();
        return;
    }
    m_waiting = std::move(action);
    m_stop.request_stop();
    m_timer.Stop();
    SearchInBackground();
}

void SearchViewModel::SelectFirstFrom(size_t position)
{
    if (!m_matches || m_matches->empty())
    {
        return;
    }
    const auto found = std::ranges::lower_bound(*m_matches, position, {}, &TextRange::start);
    m_documents.Active().editor->Select(found == m_matches->end() ? m_matches->front() : *found);
    m_changed();
}

bool SearchViewModel::MayReplace()
{
    const Document& document = m_documents.Active();
    if (document.isFollowed)
    {
        m_notices.Show(CurrentTexts().following());
    }
    return !document.editor->IsLocked();
}

void SearchViewModel::Replace(std::string replacement)
{
    if (!MayReplace())
    {
        return;
    }
    WhenFound([this, replacement = std::move(replacement)] {
        if (const std::optional<size_t> selected = Selected())
        {
            ReplaceInBackground({(*m_matches)[*selected]}, replacement, false);
        }
        else
        {
            SelectNext();
        }
    });
}

void SearchViewModel::ReplaceAll(std::string replacement)
{
    if (MayReplace())
    {
        WhenFound([this, replacement = std::move(replacement)] {
            ReplaceInBackground(*m_matches, replacement, true);
        });
    }
}

winrt::fire_and_forget SearchViewModel::ReplaceInBackground(Matches matches, std::string replacement,
                                                            bool isAll)
{
    try
    {
        m_stop = {};
        const std::stop_token stop = m_stop.get_token();
        const DocumentRef document = m_documents.All().Active();
        const uint64_t version = document->editor->Version();
        const TextRange scope = ScopeIn(*document);
        const std::string text = document->editor->Text();
        const SearchQuery query = m_query;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt(
            [&] { return SearchEngine{query}.PlanReplacing(text, scope, matches, replacement, stop); });

        co_await uiThread;
        const auto plan = outcome();
        if (stop.stop_requested() || document != m_documents.All().Active() ||
            document->editor->Version() != version || document->editor->IsLocked())
        {
            co_return;
        }
        const auto* problem = std::get_if<SearchProblem>(&plan);
        m_problem = problem ? std::optional{*problem} : std::nullopt;
        if (const auto* replacements = std::get_if<std::vector<Replacement>>(&plan))
        {
            document->editor->Replace(*replacements);
            if (isAll)
            {
                m_notices.Show(matches.empty() ? std::wstring{CurrentTexts().noMatches()}
                                               : CurrentTexts().replaced(matches.size()));
                Check();
            }
            else
            {
                const Replacement& done = replacements->front();
                // Otherwise a match in the new text would be the next one.
                document->editor->Select({done.range.start + done.text.size(), 0});
                SelectNext();
            }
        }
        m_changed();
    }
    catch (...)
    {
        m_errors.ReportCurrentException(ErrorContext);
    }
}

void SearchViewModel::Check()
{
    if (!m_isOpen)
    {
        return;
    }
    const Document& active = m_documents.Active();
    if (m_isInSelection && !active.editor->Scope())
    {
        // Another tab, or everything in it was deleted.
        m_isInSelection = false;
    }
    if (!IsUpToDate())
    {
        m_origin.reset();
        SearchSoon();
    }
    m_changed();
}

bool SearchViewModel::IsUpToDate() const
{
    const EditorView& editor = *m_documents.Active().editor;
    return m_matches && m_editor == &editor && m_version == editor.Version();
}

void SearchViewModel::SearchSoon()
{
    m_stop.request_stop();
    m_timer.Stop();
    m_timer.Start();
}

TextRange SearchViewModel::ScopeIn(const Document& document) const
{
    const TextRange whole{0, document.editor->Size()};
    return m_isInSelection ? document.editor->Scope().value_or(whole) : whole;
}

winrt::fire_and_forget SearchViewModel::SearchInBackground()
{
    try
    {
        m_stop = {};
        const std::stop_token stop = m_stop.get_token();
        const DocumentRef document = m_documents.All().Active();
        const uint64_t version = document->editor->Version();
        const TextRange scope = ScopeIn(*document);
        const std::string text = document->editor->Text();
        const SearchQuery query = m_query;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt([&] { return SearchEngine{query}.FindAll(text, scope, stop); });

        co_await uiThread;
        SearchOutcome<Matches> found = outcome();
        // Otherwise another search is on its way.
        if (stop.stop_requested() || document != m_documents.All().Active() ||
            document->editor->Version() != version)
        {
            co_return;
        }
        const std::function<void()> waiting = std::exchange(m_waiting, nullptr);
        if (const auto* problem = std::get_if<SearchProblem>(&found))
        {
            Take(document, version, {});
            m_problem = *problem;
        }
        else
        {
            Take(document, version, std::move(std::get<Matches>(found)));
            if (m_origin)
            {
                SelectFirstFrom(*m_origin);
            }
            if (waiting)
            {
                waiting();
            }
        }
        m_changed();
    }
    catch (...)
    {
        m_errors.ReportCurrentException(ErrorContext);
    }
}

void SearchViewModel::Take(const DocumentRef& document, uint64_t version, Matches matches)
{
    Forget();
    m_matches = std::make_shared<const Matches>(std::move(matches));
    m_document = document;
    m_editor = document->editor.get();
    m_version = version;
    if (m_isOpen)
    {
        document->editor->ShowMatches(m_matches);
    }
}

void SearchViewModel::Forget()
{
    if (const DocumentRef document = m_document.lock())
    {
        document->editor->ShowMatches(nullptr);
    }
    m_document.reset();
    m_matches.reset();
    m_problem.reset();
    m_editor = nullptr;
}

} // namespace tystie
