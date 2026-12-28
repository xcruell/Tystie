#pragma once

#include "Session/SessionStore.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Keeps tabs and unsaved texts while the user works, and brings them back at the next start. Use it only on
// the UI thread. The texts are written on another one.
class SessionViewModel
{
public:
    SessionViewModel(std::filesystem::path folder, DocumentsViewModel& documents, slipway::Notices& notices,
                     slipway::ErrorReporter& errors);
    ~SessionViewModel();
    SessionViewModel(const SessionViewModel&) = delete;
    SessionViewModel& operator=(const SessionViewModel&) = delete;

    // Before the first window shows its documents. From then on, everything is kept.
    void Restore();
    // For closing the program. If this fails, unsaved texts would be lost.
    [[nodiscard]] bool SaveNow();

private:
    using Clock = std::chrono::steady_clock;

    // What is written. All lists have one entry for each tab.
    struct Snapshot
    {
        Session session;
        std::vector<DocumentRef> documents;
        std::vector<uint64_t> versions;
        // Whether the text differs from the backup, or has none yet.
        std::vector<bool> needsBackup;

        [[nodiscard]] bool NeedsBackup() const;
    };

    [[nodiscard]] Snapshot TakeSnapshot() const;
    [[nodiscard]] static std::vector<std::optional<std::string>> CopyTexts(const Snapshot& snapshot);
    void CheckForChanges();
    // Whether it is worth writing now, or better to wait for the end of the typing.
    [[nodiscard]] bool IsTime(const Snapshot& snapshot);
    void TakeOver(slipway::Result<Session> result);

    SessionStore m_store;
    DocumentsViewModel& m_documents;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer;
    // The last list that was written.
    Session m_saved;
    std::vector<uint64_t> m_lastVersions;
    std::optional<Clock::time_point> m_changedSince;
    // Reported once, and not every few seconds.
    bool m_hasFailed{};
    Snapshot m_running;
    // Last member: waits for its thread, which uses the store.
    std::future<slipway::Result<Session>> m_result;
};

} // namespace tystie
