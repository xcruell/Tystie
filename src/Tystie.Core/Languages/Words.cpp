#include "Languages/Words.h"

#include <ranges>

#include <Windows.h>

namespace tystie
{

std::vector<std::wstring> Split(std::wstring_view text, wchar_t separator)
{
    std::vector<std::wstring> parts;
    for (const auto part : text | std::views::split(separator))
    {
        if (!part.empty())
        {
            parts.emplace_back(part.begin(), part.end());
        }
    }
    return parts;
}

std::wstring ToLower(std::wstring_view text)
{
    std::wstring result{text};
    CharLowerBuffW(result.data(), static_cast<DWORD>(result.size()));
    return result;
}

} // namespace tystie
