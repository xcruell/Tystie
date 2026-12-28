#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "Documents/TextFormat.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/FileStamp.h"

namespace tystie
{

// What has been written to a log since the last time.
struct LogUpdate
{
    // UTF-8. Complete lines, unless nothing was added to the last one for a while.
    std::string text;
    // The file was emptied or replaced, or this is the beginning. What was shown before is gone.
    bool startsOver{};
    TextEncoding encoding;
    // Reported once. It goes on as soon as the file can be read again.
    std::optional<slipway::FileError> error;
};

// Reads what other programs add to files. Never keeps a file open, so that they can rename and delete it. If
// one is replaced, whatever was added right before that and not read yet is only in the old file.
class LogFollower
{
public:
    // Runs on the thread of the follower, once until Take is called.
    using ArrivedAction = std::function<void(const std::wstring& path)>;
    // Is called inside a catch block.
    using UnexpectedErrorHandler = std::function<void()>;

    static constexpr std::chrono::milliseconds StandardInterval{300};

    LogFollower(ArrivedAction arrived, UnexpectedErrorHandler onUnexpectedError,
                std::chrono::milliseconds interval = StandardInterval);
    ~LogFollower();
    LogFollower(const LogFollower&) = delete;
    LogFollower& operator=(const LogFollower&) = delete;

    // Starts with everything that is already there. legacyCodePage is for text without Unicode.
    void Follow(const std::wstring& path, unsigned legacyCodePage);
    void Forget(const std::wstring& path);
    // Everything that has arrived, in one piece.
    [[nodiscard]] LogUpdate Take(const std::wstring& path);

private:
    struct FollowedFile
    {
        unsigned legacyCodePage{};
        // Only the thread uses these.
        std::optional<slipway::FileStamp> stamp;
        uint64_t position{};
        TextEncoding encoding;
        // The bytes before position, to recognize the file.
        std::string lastBytes;
        // The last piece did not reach the end of the file.
        bool hasMore{};
        int idleRounds{};
        int failedRounds{};
        // The rest belongs to the mutex.
        LogUpdate waiting{.startsOver = true};
        bool isReported{};
    };
    using FileRef = std::shared_ptr<FollowedFile>;

    void Run(std::stop_token stop);
    void ReadAll(const std::stop_token& stop);
    // Whether there may be more to read right now.
    [[nodiscard]] bool ReadNext(const std::wstring& path, FollowedFile& file);
    void Fail(const std::wstring& path, FollowedFile& file, const slipway::FileError& error);
    void Deliver(const std::wstring& path, FollowedFile& file, LogUpdate update);

    ArrivedAction m_arrived;
    UnexpectedErrorHandler m_onUnexpectedError;
    std::chrono::milliseconds m_interval;
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    std::map<std::wstring, FileRef, slipway::PathLess> m_files;
    bool m_isNew{};
    // Last member: the thread uses all others.
    std::jthread m_thread;
};

} // namespace tystie
