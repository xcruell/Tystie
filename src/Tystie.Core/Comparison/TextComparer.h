#pragma once

#include <cstddef>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "Search/SearchEngine.h"

namespace tystie
{

struct CompareOptions
{
    bool ignoresSpaces{};
    bool ignoresLineEndings{};

    [[nodiscard]] bool operator==(const CompareOptions&) const = default;
};

enum class RowKind
{
    Same,
    // Both sides have the line, but not with the same content.
    Changed,
    // Only the left side has it.
    Removed,
    // Only the right side has it.
    Added,
    // The two lines beside each other have nothing in common.
    Replaced,
};

struct ComparedRow
{
    RowKind kind{};
    // Lines start with 0. Empty on the side that lacks it.
    std::optional<size_t> left;
    std::optional<size_t> right;
};

// One of the two texts, arranged so that lines that belong together are beside each other. Both sides have
// the same number of lines, one for each row.
struct ComparedSide
{
    // Every line ends with "\n". Empty lines fill the gaps.
    std::string text;
    // What is different within changed lines, in text.
    std::vector<TextRange> differences;
};

struct Comparison
{
    std::vector<ComparedRow> rows;
    ComparedSide left;
    ComparedSide right;
    // The first row of each group of rows that are not the same.
    std::vector<size_t> differences;
};

// Both texts are UTF-8. Empty if stop was requested.
[[nodiscard]] std::optional<Comparison> CompareTexts(std::string_view left, std::string_view right,
                                                     const CompareOptions& options,
                                                     const std::stop_token& stop);

} // namespace tystie
