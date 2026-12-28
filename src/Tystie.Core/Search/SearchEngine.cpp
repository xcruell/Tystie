#include "Search/SearchEngine.h"

#include <algorithm>

#include <Windows.h>
#include <wil/result.h>

namespace tystie
{

namespace
{

constexpr size_t PlaneSize = 0x10000;

struct Character
{
    char32_t value;
    size_t length;
};

// text is valid, and position is where a character starts.
Character CharacterAt(std::string_view text, size_t position) noexcept
{
    const auto byte = [&](size_t offset) {
        return static_cast<char32_t>(static_cast<unsigned char>(text[position + offset]));
    };
    const char32_t first = byte(0);
    if (first < 0x80)
    {
        return {first, 1};
    }
    if (first < 0xE0)
    {
        return {((first & 0x1F) << 6) | (byte(1) & 0x3F), 2};
    }
    if (first < 0xF0)
    {
        return {((first & 0x0F) << 12) | ((byte(1) & 0x3F) << 6) | (byte(2) & 0x3F), 3};
    }
    return {((first & 0x07) << 18) | ((byte(1) & 0x3F) << 12) | ((byte(2) & 0x3F) << 6) | (byte(3) & 0x3F),
            4};
}

unsigned char FirstByteOf(char32_t character) noexcept
{
    return static_cast<unsigned char>(character < 0x80      ? character
                                      : character < 0x800   ? 0xC0 | (character >> 6)
                                      : character < 0x10000 ? 0xE0 | (character >> 12)
                                                            : 0xF0 | (character >> 18));
}

// The same for all characters that only differ in case, as Windows sees it.
char32_t Fold(char32_t character)
{
    static const std::vector<wchar_t> Folded = [] {
        std::vector<wchar_t> all(PlaneSize);
        for (size_t index = 0; index < all.size(); ++index)
        {
            all[index] = static_cast<wchar_t>(index);
        }
        std::vector<wchar_t> lower(all.size());
        THROW_LAST_ERROR_IF(LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_LOWERCASE, all.data(),
                                          static_cast<int>(all.size()), lower.data(),
                                          static_cast<int>(lower.size()), nullptr, nullptr, 0) == 0);
        return lower;
    }();
    return character < PlaneSize ? Folded[character] : character;
}

bool IsWordCharacter(char32_t character) noexcept
{
    if (character < 0x80)
    {
        return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'Z') ||
               (character >= 'a' && character <= 'z') || character == '_';
    }
    return character < PlaneSize && IsCharAlphaNumericW(static_cast<wchar_t>(character));
}

bool IsInsideOfCharacter(std::string_view text, size_t position) noexcept
{
    return position < text.size() && (static_cast<unsigned char>(text[position]) & 0xC0) == 0x80;
}

// Whether a word goes on from one side of position to the other.
bool IsInsideOfWord(std::string_view text, size_t position) noexcept
{
    if (position == 0 || position >= text.size())
    {
        return false;
    }
    size_t before = position - 1;
    while (before > 0 && IsInsideOfCharacter(text, before))
    {
        --before;
    }
    return IsWordCharacter(CharacterAt(text, before).value) &&
           IsWordCharacter(CharacterAt(text, position).value);
}

} // namespace

SearchEngine::SearchEngine(SearchQuery query) : m_query{std::move(query)}
{
    if (m_query.isPattern)
    {
        m_pattern = PatternMatcher::Create(m_query);
    }
    else if (!m_query.matchesCase)
    {
        PrepareFolding();
    }
}

void SearchEngine::PrepareFolding()
{
    for (size_t position = 0; position < m_query.text.size();)
    {
        const Character character = CharacterAt(m_query.text, position);
        m_folded.push_back(Fold(character.value));
        position += character.length;
    }
    m_firstBytes.resize(256);
    if (!m_folded.empty())
    {
        m_firstBytes[FirstByteOf(m_folded.front())] = true;
        for (char32_t character = 0; character < PlaneSize; ++character)
        {
            if (Fold(character) == m_folded.front())
            {
                m_firstBytes[FirstByteOf(character)] = true;
            }
        }
    }
}

std::optional<size_t> SearchEngine::MatchAt(std::string_view text, size_t position) const
{
    if (IsInsideOfCharacter(text, position))
    {
        return std::nullopt;
    }
    for (const char32_t expected : m_folded)
    {
        if (position >= text.size())
        {
            return std::nullopt;
        }
        const Character character = CharacterAt(text, position);
        if (Fold(character.value) != expected)
        {
            return std::nullopt;
        }
        position += character.length;
    }
    return position;
}

std::optional<TextRange> SearchEngine::FindNext(std::string_view text, size_t from, size_t to) const
{
    if (m_query.matchesCase)
    {
        const size_t found =
            text.substr(0, std::min(text.size(), to + m_query.text.size())).find(m_query.text, from);
        return found < to ? std::optional{TextRange{found, m_query.text.size()}} : std::nullopt;
    }
    for (size_t position = from; position < to; ++position)
    {
        if (m_firstBytes[static_cast<unsigned char>(text[position])])
        {
            if (const std::optional<size_t> end = MatchAt(text, position))
            {
                return TextRange{position, *end - position};
            }
        }
    }
    return std::nullopt;
}

std::optional<SearchProblem> SearchEngine::Problem() const
{
    const SearchProblem* problem = m_pattern ? std::get_if<SearchProblem>(&*m_pattern) : nullptr;
    return problem ? std::optional{*problem} : std::nullopt;
}

SearchOutcome<std::vector<TextRange>> SearchEngine::FindAll(std::string_view text, TextRange scope,
                                                            const std::stop_token& stop) const
{
    if (const std::optional<SearchProblem> problem = Problem())
    {
        return *problem;
    }
    if (m_query.text.empty())
    {
        return std::vector<TextRange>{};
    }
    // For a pattern, the text ends where the scope does.
    return m_pattern
               ? std::get<PatternMatcher>(*m_pattern).FindAll(text.substr(0, scope.End()), scope.start, stop)
               : FindText(text, scope, stop);
}

SearchOutcome<std::vector<Replacement>> SearchEngine::PlanReplacing(std::string_view text, TextRange scope,
                                                                    const std::vector<TextRange>& matches,
                                                                    std::string_view replacement,
                                                                    const std::stop_token& stop) const
{
    if (const std::optional<SearchProblem> problem = Problem())
    {
        return *problem;
    }
    std::vector<Replacement> plan;
    plan.reserve(matches.size());
    if (!m_pattern)
    {
        for (const TextRange& match : matches)
        {
            plan.push_back({match, std::string{replacement}});
        }
        return plan;
    }
    auto expanded = std::get<PatternMatcher>(*m_pattern)
                        .Expand(text.substr(0, scope.End()), scope.start, matches, replacement, stop);
    if (auto* texts = std::get_if<std::vector<std::string>>(&expanded))
    {
        for (size_t index = 0; index < matches.size(); ++index)
        {
            plan.push_back({matches[index], std::move((*texts)[index])});
        }
        return plan;
    }
    if (const auto* problem = std::get_if<SearchProblem>(&expanded))
    {
        return *problem;
    }
    return SearchStopped{};
}

SearchOutcome<std::vector<TextRange>> SearchEngine::FindText(std::string_view text, TextRange scope,
                                                             const std::stop_token& stop) const
{
    // After so many bytes, it looks whether it should stop.
    constexpr size_t PieceSize = 1024 * 1024;
    std::vector<TextRange> matches;
    const size_t end = std::min(scope.End(), text.size());
    // Matches must not reach behind the scope, but words do.
    const std::string_view searched = text.substr(0, end);
    for (size_t position = scope.start; position < end;)
    {
        if (stop.stop_requested())
        {
            return SearchStopped{};
        }
        const size_t pieceEnd = std::min(position + PieceSize, end);
        while (const std::optional<TextRange> match = FindNext(searched, position, pieceEnd))
        {
            const bool isAccepted = !m_query.matchesWholeWords || (!IsInsideOfWord(text, match->start) &&
                                                                   !IsInsideOfWord(text, match->End()));
            if (isAccepted)
            {
                matches.push_back(*match);
            }
            position = isAccepted ? match->End() : match->start + 1;
        }
        position = std::max(position, pieceEnd);
    }
    return matches;
}

std::string ReplaceRanges(std::string_view text, const std::vector<Replacement>& replacements)
{
    std::string result;
    size_t position = 0;
    for (const auto& [range, replacement] : replacements)
    {
        THROW_HR_IF(E_INVALIDARG, range.start < position || range.End() > text.size());
        result += text.substr(position, range.start - position);
        result += replacement;
        position = range.End();
    }
    result += text.substr(position);
    return result;
}

} // namespace tystie
