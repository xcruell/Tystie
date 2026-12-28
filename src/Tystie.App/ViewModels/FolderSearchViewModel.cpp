#include "pch.h"
#include "ViewModels/FolderSearchViewModel.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway/Composition/UiThread.h"
#include "ViewModels/Attempt.h"

namespace tystie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Folder search";

} // namespace

FolderSearchViewModel::FolderSearchViewModel(DocumentsViewModel& documents, slipway::ErrorReporter& errors)
    : m_documents{documents}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
    Disconnect();
}

void FolderSearchViewModel::Connect(Events events)
{
    m_events = std::move(events);
}

void FolderSearchViewModel::Disconnect()
{
    m_events = {.changed = [] {}, .cleared = [] {}, .added = [] {}};
}

void FolderSearchViewModel::Search(std::wstring folder, SearchQuery query, std::wstring filter)
{
    Clear();
    if (folder.empty() || query.text.empty())
    {
        return;
    }
    m_query = query;
    FolderSearchRequest request{
        .folder = std::move(folder), .query = std::move(query), .filter = std::move(filter)};
    for (const DocumentRef& document : m_documents.All().All())
    {
        if (!document->path.empty() && m_documents.Find(document->path))
        {
            request.openTexts.push_back({document->path,
                                         std::make_shared<const std::string>(document->editor->Text()),
                                         document->editor->Version()});
        }
    }
    m_run = std::make_shared<std::stop_source>();
    SearchInBackground(std::move(request), m_run);
    m_events.changed();
}

winrt::fire_and_forget FolderSearchViewModel::SearchInBackground(FolderSearchRequest request,
                                                                 std::shared_ptr<std::stop_source> run)
{
    try
    {
        co_await winrt::resume_background();

        const auto found = [this, run](FileMatches file) {
            slipway::PostToUiThread(m_dispatcher, [this, run, file = std::move(file)]() mutable {
                m_errors.Guard(ErrorContext, [&] {
                    if (run == m_run)
                    {
                        Add(std::move(file));
                    }
                });
            });
        };
        const auto outcome = Attempt([&] { return SearchFolder(request, found, run->get_token()); });

        // In the same way as the files, so that it arrives after them.
        slipway::PostToUiThread(m_dispatcher, [this, run, outcome] {
            m_errors.Guard(ErrorContext, [&] {
                if (run == m_run)
                {
                    m_run.reset();
                    Finish(outcome());
                }
            });
        });
    }
    catch (...)
    {
        m_errors.ReportCurrentException(ErrorContext);
    }
}

void FolderSearchViewModel::Stop()
{
    if (m_run)
    {
        m_run->request_stop();
    }
}

void FolderSearchViewModel::Clear()
{
    Stop();
    m_run.reset();
    m_files.clear();
    m_rows.clear();
    m_matches = 0;
    m_searchedFiles.reset();
    m_replaced.reset();
    m_problem.reset();
    m_events.cleared();
    m_events.changed();
}

bool FolderSearchViewModel::IsRunning() const noexcept
{
    return m_run != nullptr;
}

std::wstring FolderSearchViewModel::Summary() const
{
    const Texts& texts = CurrentTexts();
    if (m_problem)
    {
        return m_problem->Message();
    }
    if (m_replaced)
    {
        return texts.replaced(*m_replaced);
    }
    if (!m_run && !m_searchedFiles)
    {
        return texts.folderHint();
    }
    std::wstring summary = m_files.empty() && !m_run ? std::wstring{texts.noMatches()}
                                                     : texts.foundInFiles(m_matches, m_files.size());
    if (m_searchedFiles)
    {
        summary += L"   " + texts.searchedFiles(*m_searchedFiles);
    }
    return summary;
}

const std::vector<FolderSearchViewModel::Row>& FolderSearchViewModel::Rows() const noexcept
{
    return m_rows;
}

const FileMatches& FolderSearchViewModel::File(const Row& row) const
{
    return m_files.at(row.file).matches;
}

void FolderSearchViewModel::Add(FileMatches file)
{
    const size_t index = m_files.size();
    const size_t count = file.matches.size();
    m_rows.push_back({.file = index});
    for (size_t match = 0; match < count; ++match)
    {
        m_rows.push_back({.file = index, .match = match});
    }
    m_matches += count;
    m_files.push_back({std::move(file), std::vector<bool>(count, true)});
    m_events.added();
    m_events.changed();
}

void FolderSearchViewModel::AddMessage(std::wstring message)
{
    m_rows.push_back({.message = std::move(message)});
}

void FolderSearchViewModel::Finish(const FolderSearchSummary& summary)
{
    const Texts& texts = CurrentTexts();
    m_searchedFiles = summary.searchedFiles;
    m_problem = summary.problem;
    if (summary.isCutOff)
    {
        AddMessage(texts.cutOff());
    }
    if (!summary.unread.empty())
    {
        AddMessage(texts.notSearched(summary.unread.size()));
    }
    for (const UnreadFile& file : summary.unread)
    {
        const std::wstring reason = std::holds_alternative<OnlyInCloud>(file.reason)
                                        ? std::wstring{texts.onlyInCloud()}
                                    : std::holds_alternative<SearchProblem>(file.reason)
                                        ? std::get<SearchProblem>(file.reason).Message()
                                        : std::get<slipway::FileError>(file.reason).Message();
        AddMessage(std::format(L"{}   {}", file.path, reason));
    }
    m_events.added();
    m_events.changed();
}

bool FolderSearchViewModel::IsChosen(const Row& row) const
{
    const std::vector<bool>& chosen = m_files.at(row.file).chosen;
    return row.match ? chosen.at(*row.match) : std::ranges::find(chosen, false) == chosen.end();
}

void FolderSearchViewModel::Choose(const Row& row, bool isChosen)
{
    std::vector<bool>& chosen = m_files.at(row.file).chosen;
    if (row.match)
    {
        chosen.at(*row.match) = isChosen;
    }
    else
    {
        chosen.assign(chosen.size(), isChosen);
    }
    m_events.changed();
}

void FolderSearchViewModel::Open(const Row& row)
{
    const FileMatches& file = File(row);
    m_documents.OpenAt(file.path, file.matches.at(row.match.value_or(0)).range);
}

FolderSearchViewModel::Chosen FolderSearchViewModel::CountChosen() const
{
    Chosen counted;
    for (const FoundFile& file : m_files)
    {
        const auto matches = static_cast<size_t>(std::ranges::count(file.chosen, true));
        counted.matches += matches;
        counted.files += matches > 0 ? 1 : 0;
    }
    return counted;
}

void FolderSearchViewModel::ReplaceChosen(std::string replacement)
{
    std::vector<FoundFile> files = m_files;
    Clear();
    m_replaced = 0;
    Replace(std::move(files), m_query, std::move(replacement));
}

winrt::fire_and_forget FolderSearchViewModel::Replace(std::vector<FoundFile> files, SearchQuery query,
                                                      std::string replacement)
{
    try
    {
        m_run = std::make_shared<std::stop_source>();
        const std::shared_ptr<std::stop_source> run = m_run;
        m_events.changed();
        const winrt::apartment_context uiThread;
        const SearchEngine engine{std::move(query)};
        for (const FoundFile& file : files)
        {
            std::vector<TextRange> ranges;
            for (size_t match = 0; match < file.chosen.size(); ++match)
            {
                if (file.chosen[match])
                {
                    ranges.push_back(file.matches.matches[match].range);
                }
            }
            if (ranges.empty())
            {
                continue;
            }
            const auto found = FindTab(file.matches);
            const TabText* tab = found ? std::get_if<TabText>(&*found) : nullptr;
            ReplaceOutcome outcome = ReplaceRefusal::FileChanged;
            if (!found || tab)
            {
                co_await winrt::resume_background();
                const auto attempt =
                    Attempt([&] { return Prepare(file.matches, tab, engine, ranges, replacement); });
                co_await uiThread;
                outcome = Complete(attempt(), tab);
            }
            if (run != m_run)
            {
                // The user has begun something else, so what is left stays as it is.
                co_return;
            }
            if (std::holds_alternative<slipway::WrittenFile>(outcome))
            {
                *m_replaced += ranges.size();
            }
            if (const auto* problem = std::get_if<SearchProblem>(&outcome);
                problem && problem->kind == SearchProblem::Kind::InvalidReplacement)
            {
                m_run.reset();
                Restore(std::move(files), *problem);
                co_return;
            }
            Report(file.matches.path, outcome);
            if (run->stop_requested())
            {
                break;
            }
        }
        m_run.reset();
        m_events.added();
        m_events.changed();
    }
    catch (...)
    {
        m_run.reset();
        m_errors.ReportCurrentException(L"Replacing in files");
    }
}

std::optional<std::variant<FolderSearchViewModel::TabText, ReplaceRefusal>> FolderSearchViewModel::FindTab(
    const FileMatches& file) const
{
    const DocumentRef document = m_documents.Find(file.path);
    const auto* version = std::get_if<uint64_t>(&file.state);
    if (!document)
    {
        // The tab was closed since, perhaps without saving.
        return version ? std::optional<std::variant<TabText, ReplaceRefusal>>{ReplaceRefusal::FileChanged}
                       : std::nullopt;
    }
    const bool isSame = document->editor->IsLocked() ? false
                        : version ? document->editor->Version() == *version
                                  : !document->HasUnsavedChanges() &&
                                        document->stamp == std::get<slipway::FileStamp>(file.state) &&
                                        document->encoding.codePage == file.codePage;
    if (!isSame)
    {
        return ReplaceRefusal::FileChanged;
    }
    return TabText{document, document->editor->Text(), document->editor->Version()};
}

FolderSearchViewModel::Preparation FolderSearchViewModel::Prepare(const FileMatches& file, const TabText* tab,
                                                                  const SearchEngine& engine,
                                                                  const std::vector<TextRange>& matches,
                                                                  std::string_view replacement)
{
    if (!tab)
    {
        return ReplaceInFile(file.path, std::get<slipway::FileStamp>(file.state), file.codePage, engine,
                             matches, replacement);
    }
    auto plan = engine.PlanReplacing(tab->text, {0, tab->text.size()}, matches, replacement, {});
    if (const auto* problem = std::get_if<SearchProblem>(&plan))
    {
        return ReplaceOutcome{*problem};
    }
    return std::move(std::get<std::vector<Replacement>>(plan));
}

ReplaceOutcome FolderSearchViewModel::Complete(const Preparation& preparation, const TabText* tab)
{
    const auto* replacements = std::get_if<std::vector<Replacement>>(&preparation);
    if (!replacements)
    {
        return std::get<ReplaceOutcome>(preparation);
    }
    const EditorView& editor = *tab->document->editor;
    if (editor.IsLocked() || editor.Version() != tab->version)
    {
        return ReplaceRefusal::FileChanged;
    }
    editor.Replace(*replacements);
    return slipway::WrittenFile{};
}

void FolderSearchViewModel::Restore(std::vector<FoundFile> files, const SearchProblem& problem)
{
    Clear();
    for (FoundFile& file : files)
    {
        Add(std::move(file.matches));
        m_files.back().chosen = std::move(file.chosen);
    }
    m_problem = problem;
    m_events.changed();
}

void FolderSearchViewModel::Report(const std::wstring& path, const ReplaceOutcome& outcome)
{
    const Texts& texts = CurrentTexts();
    if (const auto* written = std::get_if<slipway::WrittenFile>(&outcome))
    {
        if (written->leftover)
        {
            AddMessage(texts.oldFileRemains(*written->leftover));
        }
    }
    else if (const auto* error = std::get_if<slipway::FileError>(&outcome))
    {
        AddMessage(std::format(L"{}   {}", path, error->Message()));
    }
    else if (const auto* problem = std::get_if<SearchProblem>(&outcome))
    {
        AddMessage(std::format(L"{}   {}", path, problem->Message()));
    }
    else if (std::get<ReplaceRefusal>(outcome) == ReplaceRefusal::FileChanged)
    {
        AddMessage(texts.changedSinceSearch(path));
    }
    else
    {
        AddMessage(texts.characterMissing(path));
    }
}

} // namespace tystie
