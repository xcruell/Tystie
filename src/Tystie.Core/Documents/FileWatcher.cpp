#include "Documents/FileWatcher.h"

#include <utility>

namespace tystie
{

FileWatcher::FileWatcher(ChangedAction changed, UnexpectedErrorHandler onUnexpectedError,
                         std::chrono::milliseconds interval)
    : m_changed{std::move(changed)}, m_onUnexpectedError{std::move(onUnexpectedError)}, m_interval{interval},
      m_thread{[this](std::stop_token stop) { Run(std::move(stop)); }}
{
}

FileWatcher::~FileWatcher() = default;

void FileWatcher::Watch(const std::wstring& path, const slipway::FileStamp& stamp)
{
    const std::scoped_lock lock{m_mutex};
    m_files.insert_or_assign(path, WatchedFile{.known = stamp});
}

void FileWatcher::Forget(const std::wstring& path)
{
    const std::scoped_lock lock{m_mutex};
    m_files.erase(path);
}

void FileWatcher::CheckNow()
{
    {
        const std::scoped_lock lock{m_mutex};
        m_isCheckWanted = true;
    }
    m_wake.notify_one();
}

void FileWatcher::Run(std::stop_token stop)
{
    while (!stop.stop_requested())
    {
        {
            std::unique_lock lock{m_mutex};
            m_wake.wait_for(lock, stop, m_interval, [this] { return m_isCheckWanted; });
            m_isCheckWanted = false;
        }
        try
        {
            CheckAll(stop);
        }
        catch (...)
        {
            m_onUnexpectedError();
        }
    }
}

void FileWatcher::CheckAll(const std::stop_token& stop)
{
    Files files;
    {
        const std::scoped_lock lock{m_mutex};
        files = m_files;
    }
    // Without the lock, because a network drive can take many seconds to answer.
    for (const auto& [path, file] : files)
    {
        if (stop.stop_requested())
        {
            return;
        }
        const slipway::Result<slipway::FileStamp> stamp = slipway::StampOf(path);
        if (!stamp.HasValue() && stamp.Error().kind != slipway::FileErrorKind::NotFound)
        {
            // The drive does not answer, or access is denied for a moment. That says nothing about the file.
            continue;
        }
        const std::optional<slipway::FileStamp> now =
            stamp.HasValue() ? std::optional{stamp.Value()} : std::optional<slipway::FileStamp>{};
        if (TakeOver(path, file.known, now))
        {
            m_changed(path, now);
        }
    }
}

bool FileWatcher::TakeOver(const std::wstring& path, const std::optional<slipway::FileStamp>& before,
                           const std::optional<slipway::FileStamp>& now)
{
    const std::scoped_lock lock{m_mutex};
    const auto found = m_files.find(path);
    // The program may have saved or closed the file in the meantime.
    if (found == m_files.end() || found->second.known != before)
    {
        return false;
    }
    WatchedFile& file = found->second;
    if (now == before)
    {
        file.isMissingOnce = false;
        return false;
    }
    if (!now && !std::exchange(file.isMissingOnce, true))
    {
        return false;
    }
    file = {.known = now};
    return true;
}

} // namespace tystie
