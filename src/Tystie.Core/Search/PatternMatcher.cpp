#include "Search/PatternMatcher.h"

#include <algorithm>
#include <array>

#include <Windows.h>
#include <wil/result.h>

#include <pcre2.h>

namespace tystie
{

namespace
{

// Runs wherever a match could start, which is often enough to notice that nobody wants the result any more.
constexpr std::string_view StopCheck = "(?C1)";
// How many ways PCRE2 tries for one match. Takes about a tenth of a second.
constexpr uint32_t MostAttempts = 10'000'000;
constexpr uint32_t MostKilobytes = 128 * 1024;
// Needs 320 MB.
constexpr size_t MostMatches = 20'000'000;

template <auto Free> struct Deleter
{
    template <typename Type> void operator()(Type* object) const noexcept
    {
        Free(object);
    }
};
using CompileContext = std::unique_ptr<pcre2_compile_context, Deleter<pcre2_compile_context_free>>;
using MatchContext = std::unique_ptr<pcre2_match_context, Deleter<pcre2_match_context_free>>;
using MatchData = std::unique_ptr<pcre2_match_data, Deleter<pcre2_match_data_free>>;

PCRE2_SPTR ToUnits(std::string_view text) noexcept
{
    // PCRE2 wants an address for an empty text as well.
    return reinterpret_cast<PCRE2_SPTR>(text.empty() ? "" : text.data());
}

int CheckStop(pcre2_callout_block*, void* stop) noexcept
{
    return static_cast<const std::stop_token*>(stop)->stop_requested() ? PCRE2_ERROR_CALLOUT : 0;
}

// The character that ends at this byte. PCRE2 tells the place behind the mistake.
size_t CharacterBefore(std::string_view text, size_t position)
{
    const std::string_view before = text.substr(0, std::min(position, text.size()));
    const auto characters = std::ranges::count_if(
        before, [](char unit) { return (static_cast<unsigned char>(unit) & 0xC0) != 0x80; });
    return std::max<size_t>(static_cast<size_t>(characters), 1);
}

bool IsMistakeInReplacement(int error)
{
    constexpr std::array Mistakes{PCRE2_ERROR_BADREPLACEMENT,  PCRE2_ERROR_BADREPESCAPE,
                                  PCRE2_ERROR_REPMISSINGBRACE, PCRE2_ERROR_BADSUBSTITUTION,
                                  PCRE2_ERROR_NOSUBSTRING,     PCRE2_ERROR_NOUNIQUESUBSTRING};
    return std::ranges::find(Mistakes, error) != Mistakes.end();
}

SearchProblem::Kind KindOf(int compileError)
{
    using enum SearchProblem::Kind;
    switch (compileError)
    {
    case PCRE2_ERROR_MISSING_CLOSING_PARENTHESIS:
        return UnclosedGroup;
    case PCRE2_ERROR_UNMATCHED_CLOSING_PARENTHESIS:
        return UnexpectedParenthesis;
    case PCRE2_ERROR_MISSING_SQUARE_BRACKET:
        return UnclosedSet;
    case PCRE2_ERROR_QUANTIFIER_INVALID:
        return NothingToRepeat;
    default:
        return InvalidPattern;
    }
}

TextRange RangeOf(pcre2_match_data* match)
{
    const PCRE2_SIZE* places = pcre2_get_ovector_pointer(match);
    return {places[0], places[1] - places[0]};
}

} // namespace

void PatternMatcher::CodeDeleter::operator()(pcre2_real_code_8* code) const noexcept
{
    pcre2_code_free(code);
}

PatternMatcher::PatternMatcher(Code code) : m_code{std::move(code)} {}

std::variant<PatternMatcher, SearchProblem> PatternMatcher::Create(const SearchQuery& query)
{
    const CompileContext context{pcre2_compile_context_create(nullptr)};
    THROW_IF_NULL_ALLOC(context);
    THROW_HR_IF(E_UNEXPECTED, pcre2_set_newline(context.get(), PCRE2_NEWLINE_ANYCRLF) != 0);
    if (query.matchesWholeWords)
    {
        THROW_HR_IF(E_UNEXPECTED,
                    pcre2_set_compile_extra_options(context.get(), PCRE2_EXTRA_MATCH_WORD) != 0);
    }
    const uint32_t options = PCRE2_UTF | PCRE2_UCP | PCRE2_MULTILINE | PCRE2_NEVER_BACKSLASH_C |
                             (query.matchesCase ? 0 : PCRE2_CASELESS);
    const std::string pattern = std::string{StopCheck} + query.text;
    int error = 0;
    PCRE2_SIZE position = 0;
    Code code{pcre2_compile(ToUnits(pattern), pattern.size(), options, &error, &position, context.get())};
    if (!code)
    {
        const size_t inQuery = position - std::min(position, StopCheck.size());
        return SearchProblem{KindOf(error), CharacterBefore(query.text, inQuery)};
    }
    return PatternMatcher{std::move(code)};
}

std::optional<std::variant<SearchStopped, SearchProblem>> PatternMatcher::VisitAll(
    std::string_view text, size_t start, const std::stop_token& stop, const Visit& visit) const
{
    const MatchContext context{pcre2_match_context_create(nullptr)};
    THROW_IF_NULL_ALLOC(context);
    pcre2_set_match_limit(context.get(), MostAttempts);
    pcre2_set_heap_limit(context.get(), MostKilobytes);
    pcre2_set_callout(context.get(), CheckStop, const_cast<std::stop_token*>(&stop));
    const MatchData match{pcre2_match_data_create_from_pattern(m_code.get(), nullptr)};
    THROW_IF_NULL_ALLOC(match);

    PCRE2_SIZE position = start;
    uint32_t options = 0;
    // The first call checks the whole text.
    uint32_t alreadyChecked = 0;
    do
    {
        if (stop.stop_requested())
        {
            return SearchStopped{};
        }
        const int result = pcre2_match(m_code.get(), ToUnits(text), text.size(), position,
                                       options | alreadyChecked, match.get(), context.get());
        alreadyChecked = PCRE2_NO_UTF_CHECK;
        switch (result)
        {
        case PCRE2_ERROR_NOMATCH:
            return std::nullopt;
        case PCRE2_ERROR_CALLOUT:
            return SearchStopped{};
        case PCRE2_ERROR_MATCHLIMIT:
        case PCRE2_ERROR_HEAPLIMIT:
        case PCRE2_ERROR_DEPTHLIMIT:
        case PCRE2_ERROR_RECURSELOOP:
            return SearchProblem{SearchProblem::Kind::TooExpensive};
        default:
            THROW_HR_IF_MSG(E_UNEXPECTED, result < 0, "PCRE2 error %d", result);
        }
        if (visit({match.get(), position, options}) == Next::Finish)
        {
            return std::nullopt;
        }
    } while (pcre2_next_match(match.get(), &position, &options));
    return std::nullopt;
}

SearchOutcome<std::vector<TextRange>> PatternMatcher::FindAll(std::string_view text, size_t start,
                                                              const std::stop_token& stop) const
{
    std::vector<TextRange> matches;
    const auto end = VisitAll(text, start, stop, [&matches](const Match& match) {
        matches.push_back(RangeOf(match.data));
        return matches.size() > MostMatches ? Next::Finish : Next::Continue;
    });
    if (end)
    {
        return std::visit([](const auto& reason) { return SearchOutcome<std::vector<TextRange>>{reason}; },
                          *end);
    }
    if (matches.size() > MostMatches)
    {
        return SearchProblem{SearchProblem::Kind::TooExpensive};
    }
    return matches;
}

std::variant<std::string, SearchProblem> PatternMatcher::ExpandOne(std::string_view text, const Match& match,
                                                                   std::string_view replacement) const
{
    constexpr uint32_t Substitution = PCRE2_SUBSTITUTE_MATCHED | PCRE2_SUBSTITUTE_REPLACEMENT_ONLY |
                                      PCRE2_SUBSTITUTE_EXTENDED | PCRE2_SUBSTITUTE_UNSET_EMPTY |
                                      PCRE2_SUBSTITUTE_OVERFLOW_LENGTH | PCRE2_NO_UTF_CHECK;
    std::string result(replacement.size() + 64, '\0');
    while (true)
    {
        // With the zero at the end.
        PCRE2_SIZE length = result.size() + 1;
        const int outcome =
            pcre2_substitute(m_code.get(), ToUnits(text), text.size(), match.start,
                             match.options | Substitution, match.data, nullptr, ToUnits(replacement),
                             replacement.size(), reinterpret_cast<PCRE2_UCHAR*>(result.data()), &length);
        if (outcome == PCRE2_ERROR_NOMEMORY && length != PCRE2_UNSET && length > result.size() + 1)
        {
            result.resize(length);
            continue;
        }
        if (outcome < 0)
        {
            THROW_HR_IF_MSG(E_UNEXPECTED, !IsMistakeInReplacement(outcome), "PCRE2 error %d", outcome);
            return SearchProblem{SearchProblem::Kind::InvalidReplacement,
                                 CharacterBefore(replacement, length)};
        }
        result.resize(length);
        return result;
    }
}

SearchOutcome<std::vector<std::string>> PatternMatcher::Expand(std::string_view text, size_t start,
                                                               const std::vector<TextRange>& matches,
                                                               std::string_view replacement,
                                                               const std::stop_token& stop) const
{
    std::vector<std::string> results;
    std::optional<SearchProblem> problem;
    if (matches.empty())
    {
        return results;
    }
    // Searching once more is the only way to the groups that surely finds the same.
    const auto end = VisitAll(text, start, stop, [&](const Match& match) {
        if (RangeOf(match.data) != matches[results.size()])
        {
            return Next::Continue;
        }
        std::variant<std::string, SearchProblem> expanded = ExpandOne(text, match, replacement);
        if (const auto* found = std::get_if<SearchProblem>(&expanded))
        {
            problem = *found;
            return Next::Finish;
        }
        results.push_back(std::move(std::get<std::string>(expanded)));
        return results.size() == matches.size() ? Next::Finish : Next::Continue;
    });
    if (end)
    {
        return std::visit([](const auto& reason) { return SearchOutcome<std::vector<std::string>>{reason}; },
                          *end);
    }
    if (problem)
    {
        return *problem;
    }
    THROW_HR_IF(E_INVALIDARG, results.size() != matches.size());
    return results;
}

std::string EscapePattern(std::string_view text)
{
    constexpr std::string_view Special = "\\^$.[]|()?*+{}";
    std::string pattern;
    for (const char unit : text)
    {
        if (Special.find(unit) != Special.npos)
        {
            pattern += '\\';
        }
        pattern += unit;
    }
    return pattern;
}

} // namespace tystie
