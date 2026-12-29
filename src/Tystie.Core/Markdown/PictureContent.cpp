#include "Markdown/PictureContent.h"

#include <vector>

#include <Windows.h>
#include <wil/filesystem.h>
#include <wil/resource.h>
#include <winhttp.h>

#include "Markdown/SvgDrawing.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/HttpsRequest.h"

namespace tystie
{

namespace
{

// More than that is no illustration.
constexpr size_t MostFileBytes = 64 * 1024 * 1024;
constexpr size_t MostDownloadBytes = 16 * 1024 * 1024;

} // namespace

std::optional<PictureContent> ReadPicture(std::span<const char> bytes)
{
    const std::string_view content{bytes.data(), bytes.size()};
    // A BOM may come first.
    const size_t start = content.find_first_not_of("\xEF\xBB\xBF \t\r\n");
    if (start == content.npos || content[start] != '<')
    {
        return PictureContent{.bytes = std::string{content}};
    }
    std::optional<SvgDrawing> drawing = PrepareSvg(content);
    return drawing ? std::optional{PictureContent{std::move(drawing->svg), true, drawing->width}}
                   : std::nullopt;
}

slipway::Result<PictureContent> ReadPictureFile(const std::wstring& path)
{
    const auto lastError = [&path] { return slipway::FileError::FromWin32(GetLastError(), path); };
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    LARGE_INTEGER size{};
    if (!file || !GetFileSizeEx(file.get(), &size))
    {
        return lastError();
    }
    if (size.QuadPart > static_cast<LONGLONG>(MostFileBytes))
    {
        return slipway::FileError::FromWin32(ERROR_FILE_TOO_LARGE, path);
    }
    std::vector<char> bytes(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    if (!ReadFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr))
    {
        return lastError();
    }
    bytes.resize(read);
    auto picture = ReadPicture(bytes);
    return picture ? slipway::Result{*std::move(picture)}
                   : slipway::FileError::FromWin32(ERROR_FILE_CORRUPT, path);
}

slipway::Result<PictureContent> DownloadPicture(const slipway::ProgramIdentity& program,
                                                const std::wstring& address, std::stop_token stop)
{
    const auto download = slipway::HttpsRead(program, address, MostDownloadBytes, std::move(stop));
    if (!download.HasValue())
    {
        return download.Error();
    }
    if (!download.Value().isComplete)
    {
        return slipway::FileError::FromWin32(ERROR_FILE_TOO_LARGE, address);
    }
    auto picture = ReadPicture(download.Value().bytes);
    return picture ? slipway::Result{*std::move(picture)}
                   : slipway::FileError::FromWin32(ERROR_WINHTTP_INVALID_SERVER_RESPONSE, address);
}

} // namespace tystie
