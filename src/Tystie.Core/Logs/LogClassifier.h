#pragma once

#include <cstddef>
#include <string_view>

namespace tystie
{

enum class LogLevel
{
    None,
    Error,
    Warning,
    Info,
    Debug,
};

struct LogLine
{
    LogLevel level{};
    // Behind the word for the level. 0 if the line only belongs to the one above.
    size_t levelEnd{};

    [[nodiscard]] bool operator==(const LogLine&) const = default;
};

// Finds out how important a line of a log file is. previous is the level of the line above, to which the
// lines of a stack trace belong. The word "error" in the middle of a sentence says nothing.
[[nodiscard]] LogLine ClassifyLogLine(std::string_view line, LogLevel previous);

} // namespace tystie
