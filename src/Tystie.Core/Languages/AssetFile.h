#pragma once

#include <filesystem>

#include "Slipway.Core/Platform/Json.h"

namespace tystie
{

// Reads a file that belongs to the program. Throws if it is missing or not valid.
[[nodiscard]] slipway::JsonObject ReadAsset(const std::filesystem::path& file);

} // namespace tystie
