#pragma once

#include "Languages/LanguageCatalog.h"
#include "Slipway.Core/Platform/FileTypeRegistration.h"

namespace tystie
{

// What Tystie offers itself for in Windows. Several languages share a kind, and so an icon from the folder
// icons.
[[nodiscard]] std::vector<slipway::FileType> OfferedFiles(const LanguageCatalog& catalog,
                                                          const std::filesystem::path& icons);

} // namespace tystie
