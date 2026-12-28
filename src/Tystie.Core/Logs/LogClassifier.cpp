#include "Logs/LogClassifier.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <utility>

namespace tystie
{

namespace
{

constexpr std::string_view Blanks = " \t";
constexpr std::array<std::pair<std::string_view, LogLevel>, 19> Words{{
    {"error", LogLevel::Error},     {"err", LogLevel::Error},      {"fatal", LogLevel::Error},
    {"severe", LogLevel::Error},    {"critical", LogLevel::Error}, {"crit", LogLevel::Error},
    {"panic", LogLevel::Error},     {"fail", LogLevel::Error},     {"warn", LogLevel::Warning},
    {"warning", LogLevel::Warning}, {"info", LogLevel::Info},      {"information", LogLevel::Info},
    {"notice", LogLevel::Info},     {"debug", LogLevel::Debug},    {"trace", LogLevel::Debug},
    {"verbose", LogLevel::Debug},   {"fine", LogLevel::Debug},     {"finer", LogLevel::Debug},
    {"finest", LogLevel::Debug},
}};

bool IsBlank(char character) noexcept
{
    return Blanks.find(character) != std::string_view::npos;
}

bool IsLetter(char character) noexcept
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
}

bool IsDigit(char character) noexcept
{
    return character >= '0' && character <= '9';
}

std::string ToLowerLetters(std::string_view text)
{
    std::string lower{text};
    std::ranges::transform(lower, lower.begin(), [](char character) {
        return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
    });
    return lower;
}

std::optional<LogLevel> LevelOf(std::string_view word)
{
    const auto found =
        std::ranges::find(Words, ToLowerLetters(word), &std::pair<std::string_view, LogLevel>::first);
    return found == Words.end() ? std::nullopt : std::optional{found->second};
}

bool IsUpperCase(std::string_view word) noexcept
{
    return std::ranges::none_of(word, [](char character) { return character >= 'a' && character <= 'z'; });
}

// What is in brackets: "ERROR", "Server thread/WARN", "INFO  main", "12:00:00 ERR".
std::optional<LogLevel> LevelInBrackets(std::string_view content)
{
    const size_t slash = content.rfind('/');
    if (slash != std::string_view::npos)
    {
        return LevelOf(content.substr(slash + 1));
    }
    const size_t start = std::min(content.find_first_not_of(Blanks), content.size());
    content = content.substr(start, content.find_last_not_of(Blanks) + 1 - start);
    const std::string_view first = content.substr(0, content.find_first_of(Blanks));
    const std::string_view last = content.substr(content.find_last_of(Blanks) + 1);
    for (const std::string_view word : {first, last})
    {
        // In lower case only without anything else.
        if (const auto level = LevelOf(word); level && (IsUpperCase(word) || word == content))
        {
            return level;
        }
    }
    return std::nullopt;
}

// "level=warn" or {"level":"warn"}, wherever it is in the line.
std::optional<LogLine> LevelOfField(std::string_view line)
{
    for (const std::string_view name : {"level", "severity", "lvl"})
    {
        for (size_t position = line.find(name); position != std::string_view::npos;
             position = line.find(name, position + 1))
        {
            const bool isWord = position == 0 || !IsLetter(line[position - 1]);
            const size_t separator = line.find_first_not_of("\" ", position + name.size());
            if (!isWord || separator == std::string_view::npos ||
                (line[separator] != '=' && line[separator] != ':'))
            {
                continue;
            }
            const size_t start = std::min(line.find_first_not_of("\" ", separator + 1), line.size());
            size_t end = start;
            while (end < line.size() && IsLetter(line[end]))
            {
                ++end;
            }
            if (const auto level = LevelOf(line.substr(start, end - start)))
            {
                return LogLine{*level, end};
            }
        }
    }
    return std::nullopt;
}

// Looks behind the time and the names that come before the message.
std::optional<LogLine> LevelAtStart(std::string_view line)
{
    bool hasTime = false;
    bool hasName = false;
    size_t position = 0;
    while (position < line.size())
    {
        const char first = line[position];
        if (first == '[' || first == '(' || first == '<')
        {
            const char closing = first == '[' ? ']' : first == '(' ? ')' : '>';
            const size_t end = line.find(closing, position);
            if (end == std::string_view::npos)
            {
                return std::nullopt;
            }
            if (const auto level = LevelInBrackets(line.substr(position + 1, end - position - 1)))
            {
                return LogLine{*level, end + 1};
            }
            hasTime = true;
            position = end + 1;
            continue;
        }
        if (!IsLetter(first))
        {
            // Times, dates and what separates them. "2026-12-28T12:00:00Z" is one of them.
            const size_t end =
                IsDigit(first) ? std::min(line.find_first_of(" \t[(|", position), line.size()) : position + 1;
            hasTime = hasTime || IsDigit(first);
            position = end;
            continue;
        }
        size_t end = position;
        while (end < line.size() && IsLetter(line[end]))
        {
            ++end;
        }
        const std::string_view word = line.substr(position, end - position);
        const char next = end < line.size() ? line[end] : '\0';
        const bool isAlone = next == '\0' || IsBlank(next) || next == '|' || next == '[' || next == ']';
        const auto level = LevelOf(word);
        if (level && (next == ':' || (isAlone && IsUpperCase(word))))
        {
            return LogLine{*level, end};
        }
        // One name may come first, for example that of a thread.
        const size_t nameEnd = std::min(line.find_first_of(" \t[|", position), line.size());
        const std::string_view name = line.substr(position, nameEnd - position);
        const bool isName =
            name == "main" || name.find_first_of("-_./#:0123456789") != std::string_view::npos;
        if (!hasTime || hasName || !isName)
        {
            return std::nullopt;
        }
        hasName = true;
        position = nameEnd;
    }
    return std::nullopt;
}

// "java.lang.IllegalStateException: no" or "ValueError: no".
bool IsException(std::string_view line) noexcept
{
    size_t end = 0;
    while (end < line.size() && (IsLetter(line[end]) || IsDigit(line[end]) || line[end] == '.' ||
                                 line[end] == '_' || line[end] == '$'))
    {
        ++end;
    }
    const std::string_view name = line.substr(0, end);
    const bool isEnd = end == line.size() || line[end] == ':';
    const bool isLongName = name.size() > std::string_view{"Exception"}.size();
    return isEnd && isLongName &&
           (name.ends_with("Exception") || name.ends_with("Error") || name.ends_with("Throwable"));
}

} // namespace

LogLine ClassifyLogLine(std::string_view line, LogLevel previous)
{
    line = line.substr(0, line.find_last_not_of("\r\n") + 1);
    if (line.empty())
    {
        return {};
    }
    const bool isIndented = IsBlank(line.front());
    const bool isTrace =
        line.starts_with("Caused by:") || line.starts_with("Suppressed:") || line.starts_with("... ");
    if (isIndented || isTrace)
    {
        return {.level = previous};
    }
    if (IsException(line))
    {
        return {.level = previous == LogLevel::Warning ? LogLevel::Warning : LogLevel::Error};
    }
    if (line.starts_with("Exception in thread") || line.starts_with("Traceback (most recent call last)"))
    {
        return {.level = LogLevel::Error};
    }
    if (const auto level = LevelAtStart(line))
    {
        return *level;
    }
    return LevelOfField(line).value_or(LogLine{});
}

} // namespace tystie
