#pragma once

#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/FileStamp.h"

namespace tystie
{

// Notices when other programs change, delete or rename the open files, by comparing size and time every now
// and then. Unlike the notifications of Windows, that works on every network drive, and a file that is
// replaced as a whole is no special case.
class FileWatcher
{
public:
    // stamp is empty if the file is gone. Runs on the thread of the watcher, once for each change.
    using ChangedAction =
        std::function<void(const std::wstring& path, const std::optional<slipway::FileStamp>& stamp)>;
    // Is called inside a catch block.
    using UnexpectedErrorHandler = std::function<void()>;

    static constexpr std::chrono::milliseconds StandardInterval{1500};

    FileWatcher(ChangedAction changed, UnexpectedErrorHandler onUnexpectedError,
                std::chrono::milliseconds interval = StandardInterval);
    ~FileWatcher();
    FileWatcher(const FileWatcher&) = delete;
    FileWatcher& operator=(const FileWatcher&) = delete;

    // stamp is the state that the program knows. Call it again after saving.
    void Watch(const std::wstring& path, const slipway::FileStamp& stamp);
    void Forget(const std::wstring& path);
    // Checks now, for example because the user returns to the window.
    void CheckNow();

private:
    struct WatchedFile
    {
        // Empty while the file is gone.
        std::optional<slipway::FileStamp> known;
        // Many programs delete a file for a moment when they save it.
        bool isMissingOnce{};
    };
    using Files = std::map<std::wstring, WatchedFile, slipway::PathLess>;

    void Run(std::stop_token stop);
    void CheckAll(const std::stop_token& stop);
    [[nodiscard]] bool TakeOver(const std::wstring& path, const std::optional<slipway::FileStamp>& before,
                                const std::optional<slipway::FileStamp>& now);

    ChangedAction m_changed;
    UnexpectedErrorHandler m_onUnexpectedError;
    std::chrono::milliseconds m_interval;
    std::mutex m_mutex;
    std::condition_variable_any m_wake;
    Files m_files;
    bool m_isCheckWanted{};
    // Last member: the thread uses all others.
    std::jthread m_thread;
};

} // namespace tystie
