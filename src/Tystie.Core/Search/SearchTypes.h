#pragma once

#include <string>
#include <variant>

namespace tystie
{

// Counts bytes of UTF-8.
struct TextRange
{
    size_t start{};
    size_t length{};

    [[nodiscard]] size_t End() const noexcept
    {
        return start + length;
    }
    [[nodiscard]] bool operator==(const TextRange&) const = default;
};

struct SearchQuery
{
    // UTF-8.
    std::string text;
    bool matchesCase{};
    bool matchesWholeWords{};
    // Whether text is a regular expression.
    bool isPattern{};

    [[nodiscard]] bool operator==(const SearchQuery&) const = default;
};

// What the user has to change before the search can work.
struct SearchProblem
{
    enum class Kind
    {
        UnclosedGroup,
        UnexpectedParenthesis,
        UnclosedSet,
        NothingToRepeat,
        InvalidPattern,
        InvalidReplacement,
        TooExpensive,
    };

    Kind kind{};
    // Where in the pattern or in the replacement. Starts with 1.
    size_t character{1};

    [[nodiscard]] std::wstring Message() const;
    [[nodiscard]] bool operator==(const SearchProblem&) const = default;
};

struct SearchStopped
{
};

template <typename Value> using SearchOutcome = std::variant<Value, SearchStopped, SearchProblem>;

} // namespace tystie
