#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <stop_token>
#include <vector>

namespace tystie
{

// Two parts at the same place that are not the same. One of them may be empty.
struct UnequalPart
{
    size_t leftStart{};
    size_t leftCount{};
    size_t rightStart{};
    size_t rightCount{};

    [[nodiscard]] bool operator==(const UnequalPart&) const = default;
};

// Finds what two sequences do not have in common, in order. Equal numbers stand for equal things. Prefers
// things that exist only once, because everybody would match those. The result is always right, but may be
// longer than necessary where nothing is unique. Empty if stop was requested.
[[nodiscard]] std::optional<std::vector<UnequalPart>> CompareSequences(std::span<const int> left,
                                                                       std::span<const int> right,
                                                                       const std::stop_token& stop);

} // namespace tystie
