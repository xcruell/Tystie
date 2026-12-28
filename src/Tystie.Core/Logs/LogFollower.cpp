#include "Logs/LogFollower.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include <vector>

#include "Documents/DocumentLoader.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

constexpr size_t PieceSize = 8 * 1024 * 1024;
// So much may wait for the window.
constexpr size_t MostWaiting = 4 * PieceSize;
constexpr size_t RememberedBytes = 64;
// After so many rounds without anything new, an incomplete line is the last one.
constexpr int PatientRounds = 7;
// Files are missing for a moment while they are replaced.
constexpr int HarmlessFailures = 3;

bool IsUtf16(unsigned codePage) noexcept
{
    return codePage == TextEncoding::Utf16LittleEndian || codePage == TextEncoding::Utf16BigEndian;
}

// Behind the last line feed, or 0.
size_t EndOfLines(std::string_view bytes, unsigned codePage) noexcept
{
    if (!IsUtf16(codePage))
    {
        return bytes.rfind('\n') + 1;
    }
    const std::string_view lineFeed = codePage == TextEncoding::Utf16LittleEndian
                                          ? std::string_view{"\n\0", 2}
                                          : std::string_view{"\0\n", 2};
    for (size_t position = bytes.size() / 2 * 2; position >= 2; position -= 2)
    {
        if (bytes.substr(position - 2, 2) == lineFeed)
        {
            return position;
        }
    }
    return 0;
}

// Without a last character that is not there completely.
size_t EndOfCharacters(std::string_view bytes, unsigned codePage) noexcept
{
    if (IsUtf16(codePage))
    {
        return bytes.size() / 2 * 2;
    }
    if (codePage != TextEncoding::Utf8)
    {
        return bytes.size();
    }
    constexpr size_t LongestCharacter = 4;
    for (size_t length = 1; length <= std::min(LongestCharacter, bytes.size()); ++length)
    {
        const auto byte = static_cast<unsigned char>(bytes[bytes.size() - length]);
        if ((byte & 0xC0) != 0x80)
        {
            const size_t needed = byte >= 0xF0 ? 4 : byte >= 0xE0 ? 3 : byte >= 0xC0 ? 2 : 1;
            return needed > length ? bytes.size() - length : bytes.size();
        }
    }
    return bytes.size();
}

// Only for showing: some programs mix encodings in one file, which should not hide the rest of it.
std::string DecodeForDisplay(std::string_view bytes, unsigned codePage)
{
    std::optional<DecodedText> decoded = Decode(bytes, codePage);
    if (!decoded && !IsUtf16(codePage))
    {
        decoded = Decode(bytes, TextEncoding::Western);
    }
    if (decoded)
    {
        return std::move(decoded->text);
    }
    std::wstring units(bytes.size() / 2, L'\0');
    std::memcpy(units.data(), bytes.data(), units.size() * 2);
    if (codePage == TextEncoding::Utf16BigEndian)
    {
        std::ranges::transform(units, units.begin(),
                               [](wchar_t unit) { return static_cast<wchar_t>(_byteswap_ushort(unit)); });
    }
    // Replaces what is not valid.
    return slipway::ToUtf8(units);
}

} // namespace

LogFollower::LogFollower(ArrivedAction arrived, UnexpectedErrorHandler onUnexpectedError,
                         std::chrono::milliseconds interval)
    : m_arrived{std::move(arrived)}, m_onUnexpectedError{std::move(onUnexpectedError)}, m_interval{interval},
      m_thread{[this](std::stop_token stop) { Run(std::move(stop)); }}
{
}

LogFollower::~LogFollower() = default;

void LogFollower::Follow(const std::wstring& path, unsigned legacyCodePage)
{
    const auto file = std::make_shared<FollowedFile>();
    file->legacyCodePage = legacyCodePage;
    {
        const std::scoped_lock lock{m_mutex};
        m_files.insert_or_assign(path, file);
        m_isNew = true;
    }
    m_wake.notify_one();
}

void LogFollower::Forget(const std::wstring& path)
{
    const std::scoped_lock lock{m_mutex};
    m_files.erase(path);
}

LogUpdate LogFollower::Take(const std::wstring& path)
{
    const std::scoped_lock lock{m_mutex};
    const auto found = m_files.find(path);
    if (found == m_files.end())
    {
        return {};
    }
    FollowedFile& file = *found->second;
    file.isReported = false;
    LogUpdate update = std::move(file.waiting);
    file.waiting = {.encoding = update.encoding};
    return update;
}

void LogFollower::Run(std::stop_token stop)
{
    while (!stop.stop_requested())
    {
        {
            std::unique_lock lock{m_mutex};
            m_wake.wait_for(lock, stop, m_interval, [this] { return m_isNew; });
            m_isNew = false;
        }
        try
        {
            ReadAll(stop);
        }
        catch (...)
        {
            m_onUnexpectedError();
        }
    }
}

void LogFollower::ReadAll(const std::stop_token& stop)
{
    std::vector<std::pair<std::wstring, FileRef>> files;
    {
        const std::scoped_lock lock{m_mutex};
        files.assign(m_files.begin(), m_files.end());
    }
    for (const auto& [path, file] : files)
    {
        const auto hasRoom = [this, &file] {
            const std::scoped_lock lock{m_mutex};
            return file->waiting.text.size() < MostWaiting;
        };
        while (!stop.stop_requested() && hasRoom() && ReadNext(path, *file))
        {
        }
    }
}

bool LogFollower::ReadNext(const std::wstring& path, FollowedFile& file)
{
    const slipway::Result<slipway::FileStamp> stamp = slipway::StampOf(path);
    if (!stamp.HasValue())
    {
        Fail(path, file, stamp.Error());
        return false;
    }
    const slipway::FileStamp now = stamp.Value();
    if (file.stamp == now && file.failedRounds == 0 && !file.hasMore)
    {
        // The end of the last line is shown once, when nothing follows.
        if (now.size == file.position || ++file.idleRounds != PatientRounds)
        {
            return false;
        }
    }
    else
    {
        file.idleRounds = 0;
    }

    if (file.position >= LargestFile && now.size > file.position)
    {
        Fail(path, file, {slipway::FileErrorKind::Unsupported, ERROR_FILE_TOO_LARGE, path});
        return false;
    }
    const uint64_t start = file.position - file.lastBytes.size();
    const slipway::Result<FileBytes> part = ReadFilePart(path, start, file.lastBytes.size() + PieceSize);
    if (!part.HasValue())
    {
        Fail(path, file, part.Error());
        return false;
    }
    file.failedRounds = 0;
    file.stamp = part.Value().stamp;
    const std::string& read = part.Value().bytes;
    if (!read.starts_with(file.lastBytes))
    {
        file.position = 0;
        file.lastBytes.clear();
        file.stamp.reset();
        Deliver(path, file, {.startsOver = true});
        return true;
    }
    const std::string_view added = std::string_view{read}.substr(file.lastBytes.size());
    if (file.position == 0)
    {
        const std::string_view lines = added.substr(0, EndOfLines(added, TextEncoding::Utf8));
        file.encoding.codePage = DetectCodePage(lines.empty() ? added : lines, file.legacyCodePage);
    }
    const unsigned codePage = file.encoding.codePage;
    file.hasMore = added.size() == PieceSize;
    const size_t lines = EndOfLines(added, codePage);
    const size_t end = file.idleRounds == PatientRounds || (file.hasMore && lines == 0)
                           ? EndOfCharacters(added, codePage)
                           : lines;
    if (end == 0)
    {
        return false;
    }
    file.lastBytes = read.substr(0, file.lastBytes.size() + end);
    file.lastBytes.erase(0, file.lastBytes.size() - std::min(file.lastBytes.size(), RememberedBytes));
    file.position += end;
    Deliver(path, file,
            {.text = DecodeForDisplay(added.substr(0, end), codePage), .encoding = file.encoding});
    return file.hasMore;
}

void LogFollower::Fail(const std::wstring& path, FollowedFile& file, const slipway::FileError& error)
{
    if (++file.failedRounds == HarmlessFailures)
    {
        Deliver(path, file, {.encoding = file.encoding, .error = error});
    }
}

void LogFollower::Deliver(const std::wstring& path, FollowedFile& file, LogUpdate update)
{
    {
        const std::scoped_lock lock{m_mutex};
        LogUpdate& waiting = file.waiting;
        if (update.startsOver)
        {
            waiting = std::move(update);
        }
        else
        {
            waiting.text += update.text;
            waiting.encoding = update.encoding;
            waiting.error = std::move(update.error);
        }
        if (std::exchange(file.isReported, true))
        {
            return;
        }
    }
    m_arrived(path);
}

} // namespace tystie
