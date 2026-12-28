#pragma once

#include "Search/SearchEngine.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Finds and replaces in the active document. The matches follow the text while the user edits it. Use it only
// on the UI thread.
class SearchViewModel
{
public:
    using Matches = std::vector<TextRange>;

    SearchViewModel(DocumentsViewModel& documents, slipway::Notices& notices, slipway::ErrorReporter& errors);
    SearchViewModel(const SearchViewModel&) = delete;
    SearchViewModel& operator=(const SearchViewModel&) = delete;

    // changed runs whenever something of the state below is different.
    void Connect(std::function<void()> changed);
    void Disconnect();

    // Takes over what is selected: a few words are searched for, several lines are searched in.
    void Open();
    void Close();
    [[nodiscard]] bool IsOpen() const noexcept;

    [[nodiscard]] const SearchQuery& Query() const noexcept;
    // Selects the first match while the user is typing.
    void Query(SearchQuery query);
    [[nodiscard]] bool IsInSelection() const noexcept;
    void IsInSelection(bool isInSelection);

    // Why the query, or replacing with it, does not work.
    [[nodiscard]] const std::optional<SearchProblem>& Problem() const noexcept;
    // Null while it is searching for the first time.
    [[nodiscard]] const std::shared_ptr<const Matches>& Found() const noexcept;
    // The index of the match that is selected.
    [[nodiscard]] std::optional<size_t> Selected() const;

    // Go on at the other end if nothing follows.
    void SelectNext();
    void SelectPrevious();
    // The selected match, or else it only selects the next one.
    void Replace(std::string replacement);
    void ReplaceAll(std::string replacement);

    // Searches again if the text or the tab is another one.
    void Check();

private:
    // Otherwise the user learns why.
    [[nodiscard]] bool MayReplace();
    void SearchSoon();
    // Runs action as soon as the matches belong to the text and to the query, but not if there is a problem.
    void WhenFound(std::function<void()> action);
    winrt::fire_and_forget SearchInBackground();
    [[nodiscard]] TextRange ScopeIn(const Document& document) const;
    winrt::fire_and_forget ReplaceInBackground(Matches matches, std::string replacement, bool isAll);
    void Take(const DocumentRef& document, uint64_t version, Matches matches);
    // The document does not show them any more.
    void Forget();
    [[nodiscard]] bool IsUpToDate() const;
    void SelectFirstFrom(size_t position);

    DocumentsViewModel& m_documents;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer;
    std::function<void()> m_changed;
    bool m_isOpen{};
    SearchQuery m_query;
    bool m_isInSelection{};
    std::shared_ptr<const Matches> m_matches;
    std::optional<SearchProblem> m_problem;
    // See WhenFound.
    std::function<void()> m_waiting;
    // What m_matches belongs to.
    std::weak_ptr<Document> m_document;
    const EditorView* m_editor{};
    uint64_t m_version{};
    // Where the user was before the search moved the caret. Empty if it should not.
    std::optional<size_t> m_origin;
    std::stop_source m_stop;
};

} // namespace tystie
