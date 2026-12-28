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

// Other programs may keep writing to the file, or replace it.
wil::unique_hfile OpenForReading(const std::wstring& path)
{
    return wil::unique_hfile{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                         FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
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

slipway::Result<FileBytes> ReadFileBytes(const std::wstring& path, const LoadProgress& progress,
                                         std::stop_token stop)
{
    const wil::unique_hfile file = OpenForReading(path);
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
    slipway::Result<std::string> bytes = ReadBytes(file.get(), path, stamp.Value().size, progress, stop);
    if (!bytes.HasValue())
    {
        return bytes.Error();
    }
    return FileBytes{std::move(bytes).Value(), stamp.Value()};
}

slipway::Result<std::string> ReadFirstBytes(const std::wstring& path, size_t count)
{
    const wil::unique_hfile file = OpenForReading(path);
    if (!file)
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    return ReadBytes(file.get(), path, count, [](double) {}, {});
}

slipway::Result<FileBytes> ReadFilePart(const std::wstring& path, uint64_t start, size_t count)
{
    const wil::unique_hfile file = OpenForReading(path);
    if (!file)
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    // Before reading, so that whatever is added meanwhile is noticed the next time.
    const slipway::Result<slipway::FileStamp> stamp = slipway::StampOf(file.get(), path);
    if (!stamp.HasValue())
    {
        return stamp.Error();
    }
    LARGE_INTEGER position{};
    position.QuadPart = static_cast<LONGLONG>(start);
    if (!SetFilePointerEx(file.get(), position, nullptr, FILE_BEGIN))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    const uint64_t rest = stamp.Value().size - std::min(start, stamp.Value().size);
    slipway::Result<std::string> bytes =
        ReadBytes(file.get(), path, std::min<uint64_t>(rest, count), [](double) {}, {});
    if (!bytes.HasValue())
    {
        return bytes.Error();
    }
    return FileBytes{std::move(bytes).Value(), stamp.Value()};
}

slipway::Result<LoadedDocument> LoadDocument(const std::wstring& path, std::optional<unsigned> codePage,
                                             const LoadProgress& progress, std::stop_token stop)
{
    const slipway::Result<FileBytes> content = ReadFileBytes(path, progress, std::move(stop));
    if (!content.HasValue())
    {
        return content.Error();
    }
    const std::string& bytes = content.Value().bytes;
    std::optional<DecodedText> decoded = codePage ? Decode(bytes, *codePage) : DecodeAny(bytes);
    if (!decoded)
    {
        return FileError{FileErrorKind::Damaged, ERROR_NO_UNICODE_TRANSLATION, path};
    }
    const LineEndingCounts lineEndings = CountLineEndings(decoded->text);
    return LoadedDocument{std::move(decoded->text), decoded->encoding, lineEndings, content.Value().stamp};
}

} // namespace tystie
