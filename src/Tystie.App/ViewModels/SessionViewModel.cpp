#include "pch.h"
#include "ViewModels/SessionViewModel.h"

#include "Language/Texts.h"

namespace tystie
{

namespace
{

using namespace std::chrono_literals;

constexpr const wchar_t* ErrorContext = L"Recovery";
constexpr auto CheckInterval = 1s;
// While somebody types without a pause.
constexpr auto LongestWait = 5s;
// If only the caret or the tabs have changed.
constexpr auto WaitWithoutText = 10s;
// After an error, for example because the disk is full.
constexpr auto WaitAfterError = 30s;
// Every backup writes the whole text. Large ones are written less often, because that takes time and wears
// out the disk.
constexpr size_t BytesPerSecondOfWaiting = 4 * 1024 * 1024;

slipway::Result<Session> Write(const SessionStore& store, Session session,
                               const std::vector<std::optional<std::string>>& texts)
{
    for (size_t index = 0; index < texts.size(); ++index)
    {
        if (texts[index])
        {
            slipway::Result<std::wstring> name = store.KeepText(*texts[index]);
            if (!name.HasValue())
            {
                return name.Error();
            }
            session.tabs[index].backup = std::move(name).Value();
        }
    }
    if (const auto error = store.SaveTabs(session))
    {
        return *error;
    }
    return session;
}

std::wstring Join(const std::vector<std::wstring>& lines)
{
    std::wstring text;
    for (const std::wstring& line : lines)
    {
        text += L"\n" + line;
    }
    return text;
}

} // namespace

bool SessionViewModel::Snapshot::NeedsBackup() const
{
    return std::ranges::find(needsBackup, true) != needsBackup.end();
}

SessionViewModel::SessionViewModel(std::filesystem::path folder, DocumentsViewModel& documents,
                                   slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_store{std::move(folder)}, m_documents{documents}, m_notices{notices}, m_errors{errors},
      m_timer{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer()}
{
    m_timer.Interval(CheckInterval);
    m_timer.Tick([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [this] { CheckForChanges(); }); });
}

SessionViewModel::~SessionViewModel()
{
    m_timer.Stop();
}

void SessionViewModel::Restore()
{
    slipway::Result<RestoredSession> session = m_store.Load();
    if (!session.HasValue())
    {
        // Nothing is written from now on, because that could remove the texts that cannot be read.
        m_notices.Show(CurrentTexts().sessionNotRestored(session.Error().Message()));
        return;
    }
    RestoredSession restored = std::move(session).Value();
    if (!restored.damaged.empty())
    {
        m_notices.Show(CurrentTexts().backupsDamaged(Join(restored.damaged)));
    }
    m_documents.Restore(std::move(restored));
    m_timer.Start();
}

SessionViewModel::Snapshot SessionViewModel::TakeSnapshot() const
{
    Snapshot snapshot;
    for (const DocumentRef& document : m_documents.All().All())
    {
        if (document->IsUntouched())
        {
            continue;
        }
        if (document == m_documents.All().Active())
        {
            snapshot.session.active = snapshot.session.tabs.size();
        }
        const uint64_t version = document->editor->Version();
        const bool isUnsaved = document->HasUnsavedChanges();
        const bool hasBackup = isUnsaved && !document->backup.empty() && document->backupVersion == version;
        snapshot.session.tabs.push_back({.path = document->path,
                                         .name = document->name,
                                         .encoding = document->encoding,
                                         .lineEnding = document->lineEnding,
                                         .stamp = isUnsaved ? document->stamp : std::nullopt,
                                         .place = document->waitingPlace.value_or(document->editor->Place()),
                                         .language = document->chosenLanguage,
                                         .backup = hasBackup ? document->backup : std::wstring{},
                                         .look = document->look,
                                         .group = document->group});
        snapshot.documents.push_back(document);
        snapshot.versions.push_back(version);
        snapshot.needsBackup.push_back(isUnsaved && !hasBackup);
    }
    // An untouched text is not kept, and its group could be left without a tab.
    std::ranges::copy_if(m_documents.Groups(), std::back_inserter(snapshot.session.groups),
                         [&snapshot](const slipway::TabGroup& group) {
                             return std::ranges::find(snapshot.session.tabs, group.number,
                                                      &SessionTab::group) != snapshot.session.tabs.end();
                         });
    return snapshot;
}

std::vector<std::optional<std::string>> SessionViewModel::CopyTexts(const Snapshot& snapshot)
{
    std::vector<std::optional<std::string>> texts(snapshot.documents.size());
    for (size_t index = 0; index < texts.size(); ++index)
    {
        if (snapshot.needsBackup[index])
        {
            texts[index] = snapshot.documents[index]->editor->Text();
        }
    }
    return texts;
}

bool SessionViewModel::IsTime(const Snapshot& snapshot)
{
    const bool isTyping = snapshot.versions != std::exchange(m_lastVersions, snapshot.versions);
    if (snapshot.session == m_saved && !snapshot.NeedsBackup())
    {
        m_changedSince.reset();
        return false;
    }
    const Clock::time_point now = Clock::now();
    m_changedSince = m_changedSince.value_or(now);
    const Clock::duration waited = now - *m_changedSince;
    if (m_hasFailed)
    {
        return waited >= WaitAfterError;
    }
    if (!snapshot.NeedsBackup())
    {
        return waited >= WaitWithoutText;
    }
    size_t size = 0;
    for (size_t index = 0; index < snapshot.documents.size(); ++index)
    {
        size += snapshot.needsBackup[index] ? snapshot.documents[index]->editor->Size() : 0;
    }
    return waited >= std::chrono::seconds{size / BytesPerSecondOfWaiting} &&
           (!isTyping || waited >= LongestWait);
}

void SessionViewModel::CheckForChanges()
{
    if (m_result.valid())
    {
        if (m_result.wait_for(0s) != std::future_status::ready)
        {
            return;
        }
        TakeOver(m_result.get());
    }
    Snapshot snapshot = TakeSnapshot();
    if (!IsTime(snapshot))
    {
        return;
    }
    m_changedSince.reset();
    m_result = std::async(std::launch::async,
                          [&store = m_store, session = snapshot.session, texts = CopyTexts(snapshot)] {
                              const auto apartment = wil::CoInitializeEx();
                              return Write(store, session, texts);
                          });
    m_running = std::move(snapshot);
}

bool SessionViewModel::SaveNow()
{
    if (!m_timer.IsRunning())
    {
        return false;
    }
    if (m_result.valid())
    {
        TakeOver(m_result.get());
    }
    m_running = TakeSnapshot();
    if (m_running.session == m_saved && !m_running.NeedsBackup())
    {
        return true;
    }
    slipway::Result<Session> result = Write(m_store, m_running.session, CopyTexts(m_running));
    const bool isSaved = result.HasValue();
    TakeOver(std::move(result));
    return isSaved;
}

void SessionViewModel::TakeOver(slipway::Result<Session> result)
{
    const Snapshot written = std::exchange(m_running, {});
    if (!result.HasValue())
    {
        if (!std::exchange(m_hasFailed, true))
        {
            m_notices.Show(CurrentTexts().sessionNotKept(result.Error().Message()));
        }
        return;
    }
    m_hasFailed = false;
    m_saved = std::move(result).Value();
    for (size_t index = 0; index < written.documents.size(); ++index)
    {
        if (written.needsBackup[index])
        {
            written.documents[index]->backup = m_saved.tabs[index].backup;
            written.documents[index]->backupVersion = written.versions[index];
        }
    }
}

} // namespace tystie
