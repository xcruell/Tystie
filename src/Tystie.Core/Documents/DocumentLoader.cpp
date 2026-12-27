#include "Documents/DocumentLoader.h"

#include <algorithm>

#include <wil/resource.h>

#include "Slipway.Core/Domain/FolderPath.h"

namespace tystie
{

namespace
{

using slipway::FileError;
using slipway::FileErrorKind;

// Reading ends where the file ended when it was opened, even if another program keeps adding to it.
slipway::Result<std::string> ReadBytes(HANDLE file, const std::wstring& path, uint64_t size,
                                       const LoadProgress& progress, const std::stop_token& stop)
{
    constexpr size_t PieceSize = 4 * 1024 * 1024;
    std::string bytes(static_cast<size_t>(size), '\0');
    size_t position = 0;
    while (position < bytes.size())
    {
        if (stop.stop_requested())
        {
            return FileError{FileErrorKind::Cancelled, ERROR_CANCELLED, path};
        }
        DWORD read = 0;
        if (!ReadFile(file, bytes.data() + position,
                      static_cast<DWORD>(std::min(PieceSize, bytes.size() - position)), &read, nullptr))
        {
            return FileError::FromWin32(GetLastError(), path);
        }
        if (read == 0)
        {
            bytes.resize(position);
        }
        position += read;
        progress(bytes.empty() ? 1.0 : static_cast<double>(position) / static_cast<double>(size));
    }
    return bytes;
}

// The one that programs without Unicode use on this computer.
unsigned LegacyCodePage() noexcept
{
    const unsigned codePage = GetACP();
    return codePage == TextEncoding::Utf8 ? TextEncoding::Western : codePage;
}

std::optional<DecodedText> DecodeAny(const std::string& bytes)
{
    const unsigned codePage = DetectCodePage(bytes, LegacyCodePage());
    std::optional<DecodedText> decoded = Decode(bytes, codePage);
    // Every byte is a character there. Not for UTF-16, which would become unreadable.
    return decoded || codePage == TextEncoding::Utf16LittleEndian || codePage == TextEncoding::Utf16BigEndian
               ? decoded
               : Decode(bytes, TextEncoding::Western);
}

} // namespace

slipway::Result<LoadedDocument> LoadDocument(const std::wstring& path, std::optional<unsigned> codePage,
                                             const LoadProgress& progress, std::stop_token stop)
{
    // Other programs may keep writing to the file, or replace it.
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (!file)
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    // Before reading: a change in the meantime then counts as one from outside.
    const slipway::Result<slipway::FileStamp> stamp = slipway::StampOf(file.get(), path);
    if (!stamp.HasValue())
    {
        return stamp.Error();
    }
    if (stamp.Value().size > LargestFile)
    {
        return FileError{FileErrorKind::Unsupported, ERROR_FILE_TOO_LARGE, path};
    }
    const slipway::Result<std::string> bytes =
        ReadBytes(file.get(), path, stamp.Value().size, progress, stop);
    if (!bytes.HasValue())
    {
        return bytes.Error();
    }
    std::optional<DecodedText> decoded =
        codePage ? Decode(bytes.Value(), *codePage) : DecodeAny(bytes.Value());
    if (!decoded)
    {
        return FileError{FileErrorKind::Damaged, ERROR_NO_UNICODE_TRANSLATION, path};
    }
    const LineEndingCounts lineEndings = CountLineEndings(decoded->text);
    return LoadedDocument{std::move(decoded->text), decoded->encoding, lineEndings, stamp.Value()};
}

} // namespace tystie
