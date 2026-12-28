#include "Search/FolderSearch.h"

#include <algorithm>
#include <filesystem>

#include <Windows.h>
#include <shlwapi.h>
#include <wil/resource.h>

#include "Documents/DocumentLoader.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/LocalContent.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

using slipway::FileError;
using slipway::FileErrorKind;

// Turns "java, .txt" into "*.java;*.txt", which Windows understands.
std::wstring CompleteFilter(std::wstring_view filter)
{
    constexpr std::wstring_view Separators = L" ;,";
    std::wstring complete;
    while (!filter.empty())
    {
        const size_t end = std::min(filter.find_first_of(Separators), filter.size());
        const std::wstring_view pattern = filter.substr(0, end);
        filter.remove_prefix(std::min(end + 1, filter.size()));
        if (pattern.empty())
        {
            continue;
        }
        const bool isExtension = pattern.find_first_of(L"*?") == pattern.npos && pattern.rfind(L'.') + 1 <= 1;
        complete += complete.empty() ? L"" : L";";
        complete += !isExtension ? L"" : pattern.front() == L'.' ? L"*" : L"*.";
        complete += pattern;
    }
    return complete;
}

size_t StartOfCharacter(std::string_view text, size_t position) noexcept
{
    while (position > 0 && position < text.size() &&
           (static_cast<unsigned char>(text[position]) & 0xC0) == 0x80)
    {
        --position;
    }
    return position;
}

std::wstring Convert(std::string_view text)
{
    return slipway::FromUtf8(text).value();
}

std::vector<FoundMatch> Describe(std::string_view text, const std::vector<TextRange>& ranges)
{
    constexpr size_t MostBefore = 60;
    constexpr size_t MostMatch = 200;
    constexpr size_t MostAfter = 200;
    constexpr std::string_view LineBreaks = "\r\n";
    std::vector<FoundMatch> matches;
    matches.reserve(ranges.size());
    size_t line = 1;
    size_t counted = 0;
    for (const TextRange& range : ranges)
    {
        const LineEndingCounts endings = CountLineEndings(text.substr(counted, range.start - counted));
        line += endings.windows + endings.unix + endings.classicMac;
        counted = range.start;
        const size_t lineBreak =
            range.start == 0 ? text.npos : text.find_last_of(LineBreaks, range.start - 1);
        size_t start = lineBreak == text.npos ? 0 : lineBreak + 1;
        // The indentation says nothing.
        start = std::min(text.find_first_not_of(" \t", start), range.start);
        if (range.start - start > MostBefore)
        {
            start = StartOfCharacter(text, range.start - MostBefore);
        }
        const size_t matchEnd =
            range.length > MostMatch ? StartOfCharacter(text, range.start + MostMatch) : range.End();
        size_t end = std::min(text.find_first_of(LineBreaks, matchEnd), text.size());
        if (end - matchEnd > MostAfter)
        {
            end = StartOfCharacter(text, matchEnd + MostAfter);
        }
        matches.push_back({.range = range,
                           .line = line,
                           .before = Convert(text.substr(start, range.start - start)),
                           .match = Convert(text.substr(range.start, matchEnd - range.start)),
                           .after = Convert(text.substr(matchEnd, end - matchEnd))});
    }
    return matches;
}

// Whether the content is no text. No text contains the character 0.
bool IsBinary(std::string_view firstBytes)
{
    const unsigned codePage = DetectCodePage(firstBytes, TextEncoding::Western);
    return codePage != TextEncoding::Utf16LittleEndian && codePage != TextEncoding::Utf16BigEndian &&
           firstBytes.find('\0') != firstBytes.npos;
}

class Search
{
public:
    Search(const FolderSearchRequest& request, const std::function<void(FileMatches)>& found,
           const std::stop_token& stop)
        : m_request{request}, m_filter{CompleteFilter(request.filter)}, m_engine{request.query},
          m_found{found}, m_stop{stop}
    {
    }

    FolderSearchSummary Run()
    {
        m_summary.problem = m_engine.Problem();
        std::vector<std::wstring> folders{m_request.folder};
        while (!folders.empty() && !IsOver())
        {
            const std::wstring folder = std::move(folders.back());
            folders.pop_back();
            // In the order of the names, and what is in a folder directly before the next one.
            std::vector<std::wstring> inside = SearchOne(folder);
            folders.insert(folders.end(), std::make_move_iterator(inside.rbegin()),
                           std::make_move_iterator(inside.rend()));
        }
        m_summary.wasStopped = m_stop.stop_requested();
        return std::move(m_summary);
    }

private:
    [[nodiscard]] bool IsOver() const
    {
        return m_stop.stop_requested() || m_summary.isCutOff || m_summary.problem;
    }

    // Returns the folders in it.
    std::vector<std::wstring> SearchOne(const std::wstring& folder)
    {
        std::vector<std::wstring> folders;
        WIN32_FIND_DATAW entry{};
        const std::wstring pattern =
            slipway::ToExtendedPath((std::filesystem::path{folder} / L"*").wstring());
        const wil::unique_hfind search{FindFirstFileExW(pattern.c_str(), FindExInfoBasic, &entry,
                                                        FindExSearchNameMatch, nullptr,
                                                        FIND_FIRST_EX_LARGE_FETCH)};
        if (!search)
        {
            m_summary.unread.push_back({folder, FileError::FromWin32(GetLastError(), folder)});
            return folders;
        }
        do
        {
            const std::wstring_view name{entry.cFileName};
            if (name == L"." || name == L".." || (entry.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0)
            {
                continue;
            }
            const std::wstring path = (std::filesystem::path{folder} / name).wstring();
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                // A link could lead back to here.
                const bool isLink = (entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 &&
                                    IsReparseTagNameSurrogate(entry.dwReserved0);
                if (!isLink)
                {
                    folders.push_back(path);
                }
            }
            else if (m_filter.empty() ||
                     PathMatchSpecExW(entry.cFileName, m_filter.c_str(), PMSF_MULTIPLE) == S_OK)
            {
                SearchFile(path, entry.dwFileAttributes);
            }
            if (IsOver())
            {
                return folders;
            }
        } while (FindNextFileW(search.get(), &entry));
        if (const DWORD error = GetLastError(); error != ERROR_NO_MORE_FILES)
        {
            m_summary.unread.push_back({folder, FileError::FromWin32(error, folder)});
        }
        return folders;
    }

    void SearchFile(const std::wstring& path, uint32_t attributes)
    {
        const auto open = std::ranges::find_if(m_request.openTexts, [&path](const OpenText& text) {
            return slipway::IsSamePath(text.path, path);
        });
        if (open != m_request.openTexts.end())
        {
            Report({.path = path, .state = open->version}, *open->text);
            return;
        }
        if (!slipway::HasLocalContent(attributes))
        {
            m_summary.unread.push_back({path, OnlyInCloud{}});
            return;
        }
        constexpr size_t EnoughToTell = 8 * 1024;
        const slipway::Result<std::string> firstBytes = ReadFirstBytes(path, EnoughToTell);
        if (!firstBytes.HasValue())
        {
            m_summary.unread.push_back({path, firstBytes.Error()});
            return;
        }
        if (IsBinary(firstBytes.Value()))
        {
            return;
        }
        const slipway::Result<LoadedDocument> document =
            LoadDocument(path, std::nullopt, [](double) {}, m_stop);
        if (document.HasValue())
        {
            const LoadedDocument& loaded = document.Value();
            Report({.path = path, .state = loaded.stamp, .codePage = loaded.encoding.codePage}, loaded.text);
        }
        else if (document.Error().kind != FileErrorKind::Cancelled)
        {
            m_summary.unread.push_back({path, document.Error()});
        }
    }

    void Report(FileMatches file, std::string_view text)
    {
        auto outcome = m_engine.FindAll(text, {0, text.size()}, m_stop);
        if (const auto* problem = std::get_if<SearchProblem>(&outcome))
        {
            m_summary.unread.push_back({std::move(file.path), *problem});
        }
        auto* ranges = std::get_if<std::vector<TextRange>>(&outcome);
        if (!ranges)
        {
            return;
        }
        ++m_summary.searchedFiles;
        const size_t allowed = MostFolderMatches - m_summary.matches;
        if (ranges->size() > allowed)
        {
            m_summary.isCutOff = true;
            ranges->resize(allowed);
        }
        if (!ranges->empty())
        {
            m_summary.matches += ranges->size();
            file.matches = Describe(text, *ranges);
            m_found(std::move(file));
        }
    }

    const FolderSearchRequest& m_request;
    std::wstring m_filter;
    SearchEngine m_engine;
    const std::function<void(FileMatches)>& m_found;
    const std::stop_token& m_stop;
    FolderSearchSummary m_summary;
};

} // namespace

FolderSearchSummary SearchFolder(const FolderSearchRequest& request,
                                 const std::function<void(FileMatches)>& found, const std::stop_token& stop)
{
    return Search{request, found, stop}.Run();
}

ReplaceOutcome ReplaceInFile(const std::wstring& path, const slipway::FileStamp& stamp, unsigned codePage,
                             const SearchEngine& engine, const std::vector<TextRange>& matches,
                             std::string_view replacement)
{
    const slipway::Result<LoadedDocument> document = LoadDocument(path, codePage, [](double) {}, {});
    if (!document.HasValue())
    {
        return document.Error();
    }
    const LoadedDocument& loaded = document.Value();
    if (loaded.stamp != stamp)
    {
        return ReplaceRefusal::FileChanged;
    }
    const auto plan = engine.PlanReplacing(loaded.text, {0, loaded.text.size()}, matches, replacement, {});
    if (const auto* problem = std::get_if<SearchProblem>(&plan))
    {
        return *problem;
    }
    const EncodedText encoded =
        Encode(ReplaceRanges(loaded.text, std::get<std::vector<Replacement>>(plan)), loaded.encoding);
    if (encoded.firstLoss)
    {
        return ReplaceRefusal::CharacterMissing;
    }
    slipway::Result<slipway::WrittenFile> written = slipway::WriteFileSafely(path, encoded.bytes, stamp);
    if (written.HasValue())
    {
        return std::move(written).Value();
    }
    if (written.Error().kind == FileErrorKind::AlreadyExists)
    {
        return ReplaceRefusal::FileChanged;
    }
    return written.Error();
}

} // namespace tystie
