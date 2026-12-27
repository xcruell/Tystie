#pragma once

#include <functional>
#include <optional>
#include <stop_token>
#include <string>

#include "Documents/TextFormat.h"
#include "Slipway.Core/Platform/FileStamp.h"

namespace tystie
{

struct LoadedDocument
{
    // UTF-8, with the line endings of the file.
    std::string text;
    TextEncoding encoding;
    LineEndingCounts lineEndings;
    // Of the content that was read.
    slipway::FileStamp stamp;
};

// The text of larger files would not fit into the editor.
inline constexpr uint64_t LargestFile = 1024ull * 1024 * 1024;

// Is called from time to time with a share from 0 to 1.
using LoadProgress = std::function<void(double)>;

// Reads a whole file. Without codePage, the encoding is recognized. Fails instead of returning a text that
// would change the file when it is saved: with Unsupported if the file is too large, and with Damaged if it
// is not valid in this encoding.
[[nodiscard]] slipway::Result<LoadedDocument> LoadDocument(const std::wstring& path,
                                                           std::optional<unsigned> codePage,
                                                           const LoadProgress& progress,
                                                           std::stop_token stop);

} // namespace tystie
