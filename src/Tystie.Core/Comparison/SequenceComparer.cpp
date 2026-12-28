#include "Comparison/SequenceComparer.h"

#include <algorithm>
#include <unordered_map>
#include <utility>

namespace tystie
{

namespace
{

using Match = std::pair<size_t, size_t>;

// The shortest way would take too long and too much memory for more.
constexpr size_t LongestForShortestWay = 1000;

// Pairs of things that exist exactly once on both sides, in an order that both sides share.
std::vector<Match> FindUniqueMatches(std::span<const int> left, std::span<const int> right)
{
    struct Occurrence
    {
        size_t leftCount{};
        size_t rightCount{};
        size_t rightIndex{};
    };
    std::unordered_map<int, Occurrence> occurrences;
    for (const int value : left)
    {
        ++occurrences[value].leftCount;
    }
    for (size_t index = 0; index < right.size(); ++index)
    {
        Occurrence& occurrence = occurrences[right[index]];
        ++occurrence.rightCount;
        occurrence.rightIndex = index;
    }
    std::vector<Match> matches;
    for (size_t index = 0; index < left.size(); ++index)
    {
        const Occurrence& occurrence = occurrences.at(left[index]);
        if (occurrence.leftCount == 1 && occurrence.rightCount == 1)
        {
            matches.emplace_back(index, occurrence.rightIndex);
        }
    }
    // The longest rising sequence. ends[n] is the last match of the best one with n + 1 members.
    constexpr size_t None = static_cast<size_t>(-1);
    std::vector<size_t> ends;
    std::vector<size_t> previous(matches.size(), None);
    for (size_t index = 0; index < matches.size(); ++index)
    {
        const auto place = std::ranges::lower_bound(ends, matches[index].second, {},
                                                    [&](size_t end) { return matches[end].second; });
        previous[index] = place == ends.begin() ? None : *std::prev(place);
        if (place == ends.end())
        {
            ends.push_back(index);
        }
        else
        {
            *place = index;
        }
    }
    std::vector<Match> result;
    for (size_t index = ends.empty() ? None : ends.back(); index != None; index = previous[index])
    {
        result.push_back(matches[index]);
    }
    std::ranges::reverse(result);
    return result;
}

// The way of Myers, "An O(ND) Difference Algorithm and Its Variations": the matches that leave the fewest
// changes.
std::vector<Match> FindShortestWay(std::span<const int> left, std::span<const int> right)
{
    const auto leftSize = static_cast<ptrdiff_t>(left.size());
    const auto rightSize = static_cast<ptrdiff_t>(right.size());
    const ptrdiff_t most = leftSize + rightSize;
    // The furthest position on the left for every diagonal, for every number of changes.
    std::vector<std::vector<ptrdiff_t>> steps;
    std::vector<ptrdiff_t> furthest(static_cast<size_t>(2 * most + 2), 0);
    const auto at = [most](ptrdiff_t diagonal) { return static_cast<size_t>(diagonal + most); };
    const auto comesFromAbove = [&at](const std::vector<ptrdiff_t>& reached, ptrdiff_t diagonal,
                                      ptrdiff_t changes) {
        return diagonal == -changes ||
               (diagonal != changes && reached[at(diagonal - 1)] < reached[at(diagonal + 1)]);
    };
    for (ptrdiff_t changes = 0; changes <= most; ++changes)
    {
        steps.push_back(furthest);
        bool isDone = false;
        for (ptrdiff_t diagonal = -changes; diagonal <= changes && !isDone; diagonal += 2)
        {
            ptrdiff_t x = comesFromAbove(furthest, diagonal, changes) ? furthest[at(diagonal + 1)]
                                                                      : furthest[at(diagonal - 1)] + 1;
            while (x < leftSize && x - diagonal < rightSize &&
                   left[static_cast<size_t>(x)] == right[static_cast<size_t>(x - diagonal)])
            {
                ++x;
            }
            furthest[at(diagonal)] = x;
            isDone = x >= leftSize && x - diagonal >= rightSize;
        }
        if (isDone)
        {
            break;
        }
    }
    std::vector<Match> matches;
    ptrdiff_t x = leftSize;
    ptrdiff_t y = rightSize;
    for (auto changes = static_cast<ptrdiff_t>(steps.size()) - 1; changes >= 0; --changes)
    {
        const std::vector<ptrdiff_t>& reached = steps[static_cast<size_t>(changes)];
        const ptrdiff_t diagonal = x - y;
        const ptrdiff_t before = comesFromAbove(reached, diagonal, changes) ? diagonal + 1 : diagonal - 1;
        const ptrdiff_t startX = changes == 0 ? 0 : reached[at(before)];
        const ptrdiff_t startY = changes == 0 ? 0 : startX - before;
        while (x > startX && y > startY && x > 0 && y > 0)
        {
            --x;
            --y;
            matches.emplace_back(x, y);
        }
        x = startX;
        y = startY;
    }
    std::ranges::reverse(matches);
    return matches;
}

struct Part
{
    size_t leftStart{};
    size_t leftEnd{};
    size_t rightStart{};
    size_t rightEnd{};
};

void SkipEqualEnds(std::span<const int> left, std::span<const int> right, Part& part)
{
    while (part.leftStart < part.leftEnd && part.rightStart < part.rightEnd &&
           left[part.leftStart] == right[part.rightStart])
    {
        ++part.leftStart;
        ++part.rightStart;
    }
    while (part.leftStart < part.leftEnd && part.rightStart < part.rightEnd &&
           left[part.leftEnd - 1] == right[part.rightEnd - 1])
    {
        --part.leftEnd;
        --part.rightEnd;
    }
}

void Add(std::vector<UnequalPart>& parts, const Part& part)
{
    const size_t leftCount = part.leftEnd - part.leftStart;
    const size_t rightCount = part.rightEnd - part.rightStart;
    if (!parts.empty() && parts.back().leftStart + parts.back().leftCount == part.leftStart &&
        parts.back().rightStart + parts.back().rightCount == part.rightStart)
    {
        parts.back().leftCount += leftCount;
        parts.back().rightCount += rightCount;
        return;
    }
    parts.push_back({part.leftStart, leftCount, part.rightStart, rightCount});
}

} // namespace

std::optional<std::vector<UnequalPart>> CompareSequences(std::span<const int> left,
                                                         std::span<const int> right,
                                                         const std::stop_token& stop)
{
    std::vector<UnequalPart> result;
    // The next one is at the end.
    std::vector<Part> open{{0, left.size(), 0, right.size()}};
    while (!open.empty())
    {
        if (stop.stop_requested())
        {
            return std::nullopt;
        }
        Part part = open.back();
        open.pop_back();
        SkipEqualEnds(left, right, part);
        const size_t leftCount = part.leftEnd - part.leftStart;
        const size_t rightCount = part.rightEnd - part.rightStart;
        if (leftCount == 0 && rightCount == 0)
        {
            continue;
        }
        std::vector<Match> matches;
        if (leftCount > 0 && rightCount > 0)
        {
            const auto leftPart = left.subspan(part.leftStart, leftCount);
            const auto rightPart = right.subspan(part.rightStart, rightCount);
            matches = FindUniqueMatches(leftPart, rightPart);
            if (matches.empty() && leftCount + rightCount <= LongestForShortestWay)
            {
                matches = FindShortestWay(leftPart, rightPart);
            }
        }
        if (matches.empty())
        {
            Add(result, part);
            continue;
        }
        std::vector<Part> between;
        Part gap{part.leftStart, 0, part.rightStart, 0};
        for (const auto& [leftMatch, rightMatch] : matches)
        {
            gap.leftEnd = part.leftStart + leftMatch;
            gap.rightEnd = part.rightStart + rightMatch;
            between.push_back(gap);
            gap.leftStart = gap.leftEnd + 1;
            gap.rightStart = gap.rightEnd + 1;
        }
        gap.leftEnd = part.leftEnd;
        gap.rightEnd = part.rightEnd;
        between.push_back(gap);
        open.insert(open.end(), between.rbegin(), between.rend());
    }
    return result;
}

} // namespace tystie
