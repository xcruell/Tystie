#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string_view>
#include <vector>

#include "Search/SearchTypes.h"

struct pcre2_real_code_8;
struct pcre2_real_match_data_8;

namespace tystie
{

// Finds a regular expression. The only class that knows PCRE2.
class PatternMatcher
{
public:
    [[nodiscard]] static std::variant<PatternMatcher, SearchProblem> Create(const SearchQuery& query);

    // All matches from start on. They can be empty. text has to be valid UTF-8.
    [[nodiscard]] SearchOutcome<std::vector<TextRange>> FindAll(std::string_view text, size_t start,
                                                                const std::stop_token& stop) const;
    // What replaces each of these matches, which FindAll has returned for the same text. replacement can
    // refer to groups, such as $1.
    [[nodiscard]] SearchOutcome<std::vector<std::string>> Expand(std::string_view text, size_t start,
                                                                 const std::vector<TextRange>& matches,
                                                                 std::string_view replacement,
                                                                 const std::stop_token& stop) const;

private:
    struct CodeDeleter
    {
        void operator()(pcre2_real_code_8* code) const noexcept;
    };
    using Code = std::unique_ptr<pcre2_real_code_8, CodeDeleter>;

    enum class Next
    {
        Continue,
        Finish,
    };
    struct Match
    {
        pcre2_real_match_data_8* data;
        // How it was searched for.
        size_t start;
        uint32_t options;
    };
    using Visit = std::function<Next(const Match& match)>;

    explicit PatternMatcher(Code code);

    // Empty if it came to the end, or to the one where visit has finished.
    [[nodiscard]] std::optional<std::variant<SearchStopped, SearchProblem>> VisitAll(
        std::string_view text, size_t start, const std::stop_token& stop, const Visit& visit) const;
    [[nodiscard]] std::variant<std::string, SearchProblem> ExpandOne(std::string_view text,
                                                                     const Match& match,
                                                                     std::string_view replacement) const;

    Code m_code;
};

// The pattern that finds exactly this text.
[[nodiscard]] std::string EscapePattern(std::string_view text);

} // namespace tystie
