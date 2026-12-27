#pragma once

#include <optional>
#include <string>
#include <vector>

namespace tystie
{

// What the program was started with: Tystie.exe [--line <n>] [--] <file> [<file> ...]
struct LaunchRequest
{
    // Complete.
    std::vector<std::wstring> files;
    // In the first file. The first line is 1.
    std::optional<size_t> line;

    // commandLine includes the program itself. Relative paths belong to the current directory. Unknown
    // options are taken for files, so that the user learns about them.
    [[nodiscard]] static LaunchRequest Parse(const wchar_t* commandLine);

    // For the running program.
    [[nodiscard]] std::vector<std::wstring> ToMessage() const;
    // Empty if message does not come from ToMessage.
    [[nodiscard]] static std::optional<LaunchRequest> FromMessage(std::vector<std::wstring> message);

    [[nodiscard]] bool operator==(const LaunchRequest&) const = default;
};

} // namespace tystie
