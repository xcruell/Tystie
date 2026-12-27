#pragma once

#include <span>
#include <string>

#include "Documents/TextFormat.h"

namespace tystie
{

// All that the user can choose, with the usual ones first.
[[nodiscard]] std::span<const TextEncoding> OfferedEncodings() noexcept;

// Names such as "UTF-8" are the same in all languages. "BOM" is the byte order mark.
[[nodiscard]] std::wstring NameOf(TextEncoding encoding);

} // namespace tystie
