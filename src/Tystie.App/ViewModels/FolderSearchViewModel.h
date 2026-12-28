#pragma once

#include "Search/FolderSearch.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Finds in the files of a folder, and replaces what the user has chosen of it. Files that are open are
// changed in their tabs. Use it only on the UI thread.
class FolderSearchViewModel
{
public:
    // A line of the results: a file, one of its matches, or a message.
    struct Row
    {
        size_t file{};
        std::optional<size_t> match;
        std::wstring message;
    };

    struct Events
    {
        // Numbers, or whether it is running.
        std::function<void()> changed;
        std::function<void()> cleared;
        // Rows were added at the end.
        std::function<void()> added;
    };

    FolderSearchViewModel(DocumentsViewModel& documents, slipway::ErrorReporter& errors);
    FolderSearchViewModel(const FolderSearchViewModel&) = delete;
    FolderSearchViewModel& operator=(const FolderSearchViewModel&) = delete;

    void Connect(Events events);
    void Disconnect();

    // Stops the previous search.
    void Search(std::wstring folder, SearchQuery query, std::wstring filter);
    void Stop();
    // Also when the user does not want to see the results any more.
    void Clear();
    [[nodiscard]] bool IsRunning() const noexcept;
    // One line about what has been found so far.
    [[nodiscard]] std::wstring Summary() const;

    [[nodiscard]] const std::vector<Row>& Rows() const noexcept;
    [[nodiscard]] const FileMatches& File(const Row& row) const;
    // For a file: whether all of its matches are chosen.
    [[nodiscard]] bool IsChosen(const Row& row) const;
    void Choose(const Row& row, bool isChosen);
    void Open(const Row& row);

    struct Chosen
    {
        size_t matches{};
        size_t files{};
    };
    [[nodiscard]] Chosen CountChosen() const;
    void ReplaceChosen(std::string replacement);

private:
    struct FoundFile
    {
        FileMatches matches;
        std::vector<bool> chosen;
    };
    winrt::fire_and_forget SearchInBackground(FolderSearchRequest request,
                                              std::shared_ptr<std::stop_source> run);
    void Add(FileMatches file);
    void AddMessage(std::wstring message);
    void Finish(const FolderSearchSummary& summary);
    // The state of a file that is open here.
    struct TabText
    {
        DocumentRef document;
        std::string text;
        uint64_t version{};
    };
    // What has to be done in a tab. Files on the disk are changed at once.
    using Preparation = std::variant<ReplaceOutcome, std::vector<Replacement>>;

    winrt::fire_and_forget Replace(std::vector<FoundFile> files, SearchQuery query, std::string replacement);
    // Empty for a file on the disk.
    [[nodiscard]] std::optional<std::variant<TabText, ReplaceRefusal>> FindTab(const FileMatches& file) const;
    [[nodiscard]] static Preparation Prepare(const FileMatches& file, const TabText* tab,
                                             const SearchEngine& engine,
                                             const std::vector<TextRange>& matches,
                                             std::string_view replacement);
    [[nodiscard]] static ReplaceOutcome Complete(const Preparation& preparation, const TabText* tab);
    // Shows files again that were not replaced.
    void Restore(std::vector<FoundFile> files, const SearchProblem& problem);
    void Report(const std::wstring& path, const ReplaceOutcome& outcome);

    DocumentsViewModel& m_documents;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    Events m_events;
    // Null while nothing is running. Results of an older run are not wanted any more.
    std::shared_ptr<std::stop_source> m_run;
    // The one that has found m_files.
    SearchQuery m_query;
    std::optional<SearchProblem> m_problem;
    std::vector<FoundFile> m_files;
    std::vector<Row> m_rows;
    size_t m_matches{};
    std::optional<size_t> m_searchedFiles;
    std::optional<size_t> m_replaced;
};

} // namespace tystie
