#include "Platform/LaunchRequest.h"

#include <algorithm>
#include <format>
#include <span>
#include <string_view>
#include <utility>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace tystie
{

namespace
{

constexpr std::wstring_view LineOption = L"--line";
constexpr std::wstring_view EndOfOptions = L"--";

std::wstring CompletePath(const std::wstring& path)
{
    const DWORD capacity = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    // Not a path at all. Opening it then reports the error.
    if (capacity == 0)
    {
        return path;
    }
    std::wstring result(capacity, L'\0');
    const DWORD length = GetFullPathNameW(path.c_str(), capacity, result.data(), nullptr);
    THROW_LAST_ERROR_IF(length == 0);
    result.resize(length);
    return result;
}

std::optional<size_t> ParseLine(std::wstring_view text)
{
    // More digits than any file has lines.
    constexpr size_t MostDigits = 10;
    if (text.empty() || text.size() > MostDigits ||
        !std::ranges::all_of(text, [](wchar_t character) { return character >= L'0' && character <= L'9'; }))
    {
        return std::nullopt;
    }
    size_t line = 0;
    for (const wchar_t digit : text)
    {
        line = line * 10 + static_cast<size_t>(digit - L'0');
    }
    return line == 0 ? std::nullopt : std::optional{line};
}

} // namespace

LaunchRequest LaunchRequest::Parse(const wchar_t* commandLine)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine, &count)};
    THROW_LAST_ERROR_IF(!arguments);

    LaunchRequest request;
    bool hasOptions = true;
    const std::span all{arguments.get(), static_cast<size_t>(count)};
    for (size_t index = 1; index < all.size(); ++index)
    {
        const std::wstring_view argument = all[index];
        if (hasOptions && argument == EndOfOptions)
        {
            hasOptions = false;
        }
        else if (hasOptions && argument == LineOption && index + 1 < all.size() && ParseLine(all[index + 1]))
        {
            request.line = ParseLine(all[++index]);
        }
        else if (!argument.empty())
        {
            request.files.push_back(CompletePath(std::wstring{argument}));
        }
    }
    return request;
}

std::vector<std::wstring> LaunchRequest::ToMessage() const
{
    std::vector<std::wstring> message{std::format(L"{}", line.value_or(0))};
    message.insert(message.end(), files.begin(), files.end());
    return message;
}

std::optional<LaunchRequest> LaunchRequest::FromMessage(std::vector<std::wstring> message)
{
    if (message.empty())
    {
        return std::nullopt;
    }
    LaunchRequest request;
    request.line = ParseLine(message.front());
    if (!request.line && message.front() != L"0")
    {
        return std::nullopt;
    }
    message.erase(message.begin());
    request.files = std::move(message);
    return request;
}

} // namespace tystie
