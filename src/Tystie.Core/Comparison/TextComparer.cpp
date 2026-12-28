#include "Comparison/TextComparer.h"

#include <algorithm>
#include <iterator>
#include <unordered_map>

#include "Comparison/SequenceComparer.h"

namespace tystie
{

namespace
{

// Longer lines are only marked as a whole.
constexpr size_t LongestDetailedLine = 20'000;

// Gives equal texts the same number.
class Numbers
{
public:
    [[nodiscard]] int Of(std::string text)
    {
        return m_numbers.try_emplace(std::move(text), static_cast<int>(m_numbers.size())).first->second;
    }

private:
    std::unordered_map<std::string, int> m_numbers;
};

// With their line endings.
std::vector<std::string_view> SplitLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    while (!text.empty())
    {
        size_t end = std::min(text.find_first_of("\r\n"), text.size() - 1);
        if (text[end] == '\r' && end + 1 < text.size() && text[end + 1] == '\n')
        {
            ++end;
        }
        lines.push_back(text.substr(0, end + 1));
        text.remove_prefix(end + 1);
    }
    return lines;
}

std::string_view WithoutEnding(std::string_view line)
{
    return line.substr(0, line.find_last_not_of("\r\n") + 1);
}

std::string Normalize(std::string_view line, const CompareOptions& options)
{
    std::string result{options.ignoresLineEndings ? WithoutEnding(line) : line};
    if (options.ignoresSpaces)
    {
        std::erase_if(result, [](char character) { return character == ' ' || character == '\t'; });
    }
    return result;
}

bool IsWordCharacter(char character) noexcept
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           (character >= '0' && character <= '9') || character == '_' ||
           static_cast<unsigned char>(character) >= 0x80;
}

// Words, and everything else one by one.
std::vector<std::string_view> SplitWords(std::string_view line)
{
    std::vector<std::string_view> words;
    while (!line.empty())
    {
        size_t length = 1;
        while (IsWordCharacter(line.front()) && length < line.size() && IsWordCharacter(line[length]))
        {
            ++length;
        }
        words.push_back(line.substr(0, length));
        line.remove_prefix(length);
    }
    return words;
}

bool IsSpace(std::string_view word) noexcept
{
    return word == " " || word == "\t";
}

struct LineDifferences
{
    // Within the lines.
    std::vector<TextRange> left;
    std::vector<TextRange> right;
    bool isSimilar{};
};

LineDifferences CompareLines(std::string_view left, std::string_view right, const CompareOptions& options)
{
    left = WithoutEnding(left);
    right = WithoutEnding(right);
    if (left.size() + right.size() > LongestDetailedLine)
    {
        return {.isSimilar = true};
    }
    const std::vector<std::string_view> leftWords = SplitWords(left);
    const std::vector<std::string_view> rightWords = SplitWords(right);
    Numbers numbers;
    const auto toNumbers = [&numbers](const std::vector<std::string_view>& words) {
        std::vector<int> result;
        std::ranges::transform(words, std::back_inserter(result),
                               [&numbers](std::string_view word) { return numbers.Of(std::string{word}); });
        return result;
    };
    const std::vector<UnequalPart> parts =
        CompareSequences(toNumbers(leftWords), toNumbers(rightWords), {}).value();
    LineDifferences result;
    size_t different = 0;
    const auto add = [&](const std::vector<std::string_view>& words, size_t start, size_t count,
                         std::string_view line, std::vector<TextRange>& ranges) {
        const auto first = words.begin() + static_cast<ptrdiff_t>(start);
        const auto last = first + static_cast<ptrdiff_t>(count);
        if (count == 0 || (options.ignoresSpaces && std::all_of(first, last, IsSpace)))
        {
            return;
        }
        const auto position = static_cast<size_t>(first->data() - line.data());
        const auto end = static_cast<size_t>(std::prev(last)->data() - line.data()) + std::prev(last)->size();
        ranges.push_back({position, end - position});
        different += end - position;
    };
    for (const UnequalPart& part : parts)
    {
        add(leftWords, part.leftStart, part.leftCount, left, result.left);
        add(rightWords, part.rightStart, part.rightCount, right, result.right);
    }
    // At least a third is the same.
    result.isSimilar = different * 3 <= (left.size() + right.size()) * 2;
    return result;
}

// Puts the rows together, one after the other.
class Builder
{
public:
    Builder(std::string_view left, std::string_view right, const CompareOptions& options)
        : m_left{SplitLines(left)}, m_right{SplitLines(right)}, m_options{options}
    {
        m_result.left.text.reserve(left.size());
        m_result.right.text.reserve(right.size());
    }

    [[nodiscard]] std::optional<Comparison> Build(const std::stop_token& stop)
    {
        const std::optional<std::vector<UnequalPart>> parts = FindUnequalLines(stop);
        if (!parts)
        {
            return std::nullopt;
        }
        size_t left = 0;
        size_t right = 0;
        for (const UnequalPart& part : *parts)
        {
            if (stop.stop_requested())
            {
                return std::nullopt;
            }
            for (; left < part.leftStart; ++left, ++right)
            {
                AddRow(RowKind::Same, left, right);
            }
            m_result.differences.push_back(m_result.rows.size());
            const size_t both = std::min(part.leftCount, part.rightCount);
            for (size_t index = 0; index < both; ++index)
            {
                AddPair(left++, right++);
            }
            for (; left < part.leftStart + part.leftCount; ++left)
            {
                AddRow(RowKind::Removed, left, std::nullopt);
            }
            for (; right < part.rightStart + part.rightCount; ++right)
            {
                AddRow(RowKind::Added, std::nullopt, right);
            }
        }
        for (; left < m_left.size(); ++left, ++right)
        {
            AddRow(RowKind::Same, left, right);
        }
        return std::move(m_result);
    }

private:
    [[nodiscard]] std::optional<std::vector<UnequalPart>> FindUnequalLines(const std::stop_token& stop) const
    {
        Numbers numbers;
        std::vector<int> sides[2];
        size_t count = 0;
        for (const auto& [lines, side] : {std::pair{&m_left, &sides[0]}, std::pair{&m_right, &sides[1]}})
        {
            side->reserve(lines->size());
            for (const std::string_view line : *lines)
            {
                constexpr size_t LinesBetweenChecks = 10'000;
                if (++count % LinesBetweenChecks == 0 && stop.stop_requested())
                {
                    return std::nullopt;
                }
                side->push_back(numbers.Of(Normalize(line, m_options)));
            }
        }
        return CompareSequences(sides[0], sides[1], stop);
    }

    void AddRow(RowKind kind, std::optional<size_t> left, std::optional<size_t> right)
    {
        m_result.rows.push_back({kind, left, right});
        m_result.left.text += left ? WithoutEnding(m_left[*left]) : std::string_view{};
        m_result.left.text += '\n';
        m_result.right.text += right ? WithoutEnding(m_right[*right]) : std::string_view{};
        m_result.right.text += '\n';
    }

    void AddPair(size_t left, size_t right)
    {
        const LineDifferences found = CompareLines(m_left[left], m_right[right], m_options);
        if (found.isSimilar)
        {
            const auto add = [](ComparedSide& side, const std::vector<TextRange>& ranges) {
                for (const TextRange& range : ranges)
                {
                    side.differences.push_back({side.text.size() + range.start, range.length});
                }
            };
            add(m_result.left, found.left);
            add(m_result.right, found.right);
        }
        AddRow(found.isSimilar ? RowKind::Changed : RowKind::Replaced, left, right);
    }

    std::vector<std::string_view> m_left;
    std::vector<std::string_view> m_right;
    CompareOptions m_options;
    Comparison m_result;
};

} // namespace

std::optional<Comparison> CompareTexts(std::string_view left, std::string_view right,
                                       const CompareOptions& options, const std::stop_token& stop)
{
    return Builder{left, right, options}.Build(stop);
}

} // namespace tystie
