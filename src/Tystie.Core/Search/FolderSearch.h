#pragma once

#include <functional>
#include <memory>
#include <variant>

#include "Search/SearchEngine.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"

namespace tystie
{

// A text that is searched instead of the file, because the user may have changed it.
struct OpenText
{
    std::wstring path;
    std::shared_ptr<const std::string> text;
    // Comes back with the matches.
    uint64_t version{};
};

struct FolderSearchRequest
{
    std::wstring folder;
    SearchQuery query;
    // Such as "*.txt; *.java". Also accepts only the extensions. Empty: all files.
    std::wstring filter;
    std::vector<OpenText> openTexts;
};

struct FoundMatch
{
    TextRange range;
    // Starts with 1.
    size_t line{1};
    // The line, or a part of it if it is long, divided at the match.
    std::wstring before;
    std::wstring match;
    std::wstring after;
};

struct FileMatches
{
    std::wstring path;
    // The state that was searched: the one of the file, or the version of an open text.
    std::variant<slipway::FileStamp, uint64_t> state;
    // Only for files.
    unsigned codePage{};
    // Never empty.
    std::vector<FoundMatch> matches;
};

// Reading the file would download it from a cloud.
struct OnlyInCloud
{
};

struct UnreadFile
{
    // Also a folder.
    std::wstring path;
    std::variant<OnlyInCloud, slipway::FileError, SearchProblem> reason;
};

struct FolderSearchSummary
{
    size_t searchedFiles{};
    size_t matches{};
    std::vector<UnreadFile> unread;
    // The query cannot be used, so nothing was searched.
    std::optional<SearchProblem> problem;
    // There were too many matches, so that some files are missing.
    bool isCutOff{};
    bool wasStopped{};
};

// More could not be shown in a useful way.
inline constexpr size_t MostFolderMatches = 50'000;

// Searches a folder and everything below it, except for binary files, for hidden ones, and for links to other
// folders. found runs on this thread.
[[nodiscard]] FolderSearchSummary SearchFolder(const FolderSearchRequest& request,
                                               const std::function<void(FileMatches)>& found,
                                               const std::stop_token& stop);

enum class ReplaceRefusal
{
    // Since it was searched.
    FileChanged,
    // The encoding of the file lacks a character of the replacement.
    CharacterMissing,
};

using ReplaceOutcome = std::variant<slipway::WrittenFile, slipway::FileError, ReplaceRefusal, SearchProblem>;

// Changes the file only if it still has the state in which engine has found these matches.
[[nodiscard]] ReplaceOutcome ReplaceInFile(const std::wstring& path, const slipway::FileStamp& stamp,
                                           unsigned codePage, const SearchEngine& engine,
                                           const std::vector<TextRange>& matches,
                                           std::string_view replacement);

} // namespace tystie
