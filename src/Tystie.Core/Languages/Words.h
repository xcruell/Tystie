#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace tystie
{

// Without empty parts.
[[nodiscard]] std::vector<std::wstring> Split(std::wstring_view text, wchar_t separator);
// By the rules of Windows, for comparing names.
[[nodiscard]] std::wstring ToLower(std::wstring_view text);

} // namespace tystie
