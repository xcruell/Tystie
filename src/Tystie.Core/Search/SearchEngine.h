#pragma once

#include "Search/PatternMatcher.h"

namespace tystie
{

struct Replacement
{
    TextRange range;
    std::string text;
};

// Finds text in text. The same for one file and for a whole folder.
class SearchEngine
{
public:
    explicit SearchEngine(SearchQuery query);

    // What is wrong with the query, before anything is searched.
    [[nodiscard]] std::optional<SearchProblem> Problem() const;
    // All matches that lie completely in scope, from front to back and without overlapping. text has to be
    // valid UTF-8.
    [[nodiscard]] SearchOutcome<std::vector<TextRange>> FindAll(std::string_view text, TextRange scope,
                                                                const std::stop_token& stop) const;
    // What to do with some of these matches. replacement can refer to groups if the query is a pattern.
    [[nodiscard]] SearchOutcome<std::vector<Replacement>> PlanReplacing(std::string_view text,
                                                                        TextRange scope,
                                                                        const std::vector<TextRange>& matches,
                                                                        std::string_view replacement,
                                                                        const std::stop_token& stop) const;

private:
    void PrepareFolding();
    [[nodiscard]] SearchOutcome<std::vector<TextRange>> FindText(std::string_view text, TextRange scope,
                                                                 const std::stop_token& stop) const;
    // The first match that starts in text between from and to.
    [[nodiscard]] std::optional<TextRange> FindNext(std::string_view text, size_t from, size_t to) const;
    // The end of the match that starts at position.
    [[nodiscard]] std::optional<size_t> MatchAt(std::string_view text, size_t position) const;

    SearchQuery m_query;
    // Only if it is a pattern.
    std::optional<std::variant<PatternMatcher, SearchProblem>> m_pattern;
    // Only if case does not matter.
    std::u32string m_folded;
    // Whether a match can start with this byte.
    std::vector<bool> m_firstBytes;
};

// The ranges have to be in order.
[[nodiscard]] std::string ReplaceRanges(std::string_view text, const std::vector<Replacement>& replacements);

} // namespace tystie
