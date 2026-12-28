#pragma once

#include <string_view>

#include "Languages/LanguageCatalog.h"

namespace tystie
{

// Guesses the language by the name of the file, and then by its first line. Null for plain text, and also if
// nothing is certain.
[[nodiscard]] const LanguageDefinition* DetectLanguage(const LanguageCatalog& catalog, std::wstring_view path,
                                                       std::string_view text);

} // namespace tystie
