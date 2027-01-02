#pragma once

#include <optional>
#include <string>

#include "Slipway.Core/Domain/FileError.h"

namespace tystie
{

// Whether Skerry is there to show files. Otherwise the Windows Explorer does it.
[[nodiscard]] bool IsSkerryInstalled();

// Opens the folder of the file, with the file selected. Does not wait for the other program.
[[nodiscard]] std::optional<slipway::FileError> ShowInFileManager(const std::wstring& file);

} // namespace tystie
