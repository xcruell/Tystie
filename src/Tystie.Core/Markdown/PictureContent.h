#pragma once

#include <optional>
#include <span>
#include <stop_token>
#include <string>

#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ProgramFolders.h"

namespace tystie
{

// An image file in the memory, ready for WinUI.
struct PictureContent
{
    std::string bytes;
    bool isDrawing{};
    // Of a drawing, see SvgDrawing.
    double width{};
};

// Recognizes a drawing by its content, because addresses of badges have no extension. Whether anything else
// is an image shows only when WinUI decodes it. Empty for a damaged drawing.
[[nodiscard]] std::optional<PictureContent> ReadPicture(std::span<const char> bytes);

[[nodiscard]] slipway::Result<PictureContent> ReadPictureFile(const std::wstring& path);

// Blocks, and tells a server that this picture is being looked at. Call it only if the user has allowed that.
[[nodiscard]] slipway::Result<PictureContent> DownloadPicture(const slipway::ProgramIdentity& program,
                                                              const std::wstring& address,
                                                              std::stop_token stop);

} // namespace tystie
