#pragma once

#include "Documents/DocumentLoader.h"
#include "Documents/FileWatcher.h"
#include "Logs/LogFollower.h"
#include "Platform/LaunchRequest.h"
#include "Session/SessionStore.h"
#include "Slipway.Core/Domain/TabList.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/Document.h"
#include "ViewModels/LanguageChoices.h"

namespace tystie
{

// What only the user can decide. Every answer that is not given means: change nothing.
struct DocumentQuestions
{
    // Changes that are not saved get lost.
    std::function<void(const Document&, std::function<void()> save, std::function<void()> discard)> unsaved;
    // The file has changed, and the text as well.
    std::function<void(const Document&, std::function<void()> keep, std::function<void()> reload,
                       std::function<void()> closed)>
        changedOutside;
    // Saving would replace another state of the file.
    std::function<void(const Document&, std::function<void()> overwrite)> overwrite;
    // The encoding lacks a character. line starts with 1.
    std::function<void(const Document&, const std::wstring& character, size_t line,
                       std::function<void()> saveAsUtf8)>
        characterLost;
    // Reading the file in another way discards the changes.
    std::function<void(const Document&, std::function<void()> discard)> reopen;
    // chosen gets the path.
    std::function<void(const Document&, std::function<void(std::wstring)> chosen)> savePath;
};

// The open documents, and everything that happens between them and their files. Lives longer than the window.
// Use it only on the UI thread.
class DocumentsViewModel
{
public:
    DocumentsViewModel(slipway::RecentFiles& recentFiles, LanguageChoices& languages,
                       slipway::Notices& notices, slipway::ErrorReporter& errors);
    DocumentsViewModel(const DocumentsViewModel&) = delete;
    DocumentsViewModel& operator=(const DocumentsViewModel&) = delete;

    // For a window that has been loaded. changed runs whenever tabs or their state have changed. A new window
    // gets new editors with the same texts.
    void Connect(winrt::Microsoft::UI::Xaml::XamlRoot const& root, DocumentQuestions questions,
                 std::function<void()> changed, std::function<void()> caretMoved,
                 std::function<void(int)> zoomed,
                 std::function<void(winrt::Windows::Foundation::Point)> menuRequested);
    void Disconnect();
    // The tabs of the last time, for the first window.
    void Restore(RestoredSession session);

    [[nodiscard]] const slipway::TabList<DocumentRef>& All() const noexcept;
    [[nodiscard]] const Document& Active() const noexcept;
    [[nodiscard]] const LanguageCatalog& Languages() const noexcept;

    void AddNew();
    // Files that are already open only become active. Without a window, they wait for it.
    void Open(const LaunchRequest& request);
    // Selects a part of the text, which may have changed since it was found.
    void OpenAt(const std::wstring& path, TextRange range);
    // Null if the file is not open, or not read yet.
    [[nodiscard]] DocumentRef Find(const std::wstring& path) const;
    void Activate(size_t tab);
    void ActivateNext();
    void ActivatePrevious();
    // Asks before changes get lost.
    void Close(size_t tab);
    void CloseActive();
    void CloseOthers(size_t tab);

    // What the user does with the tabs. Those of a group always lie side by side, and a group disappears
    // together with its last tab.
    [[nodiscard]] const std::vector<slipway::TabGroup>& Groups() const noexcept;
    void ChangeLook(size_t tab, const slipway::TabLook& look);
    // Returns its number. It starts with this tab.
    int AddGroup(size_t tab, std::wstring name);
    // TabGroup::None to leave the current one.
    void MoveToGroup(size_t tab, int group);
    // While the user drags it. place counts without the tab itself. Call SettleGroup afterwards.
    void Move(size_t tab, size_t place);
    // The tab may have been dragged into a group, or away from its own.
    void SettleGroup(size_t tab);
    // Identified by its number.
    void ChangeGroup(const slipway::TabGroup& group);
    void DissolveGroup(int group);
    void CloseGroup(int group);
    // Whether the window may close. Otherwise the user is asked, and closeWindow runs once that is settled.
    [[nodiscard]] bool MayClose(std::function<void()> closeWindow);

    void Save();
    void SaveAs();
    void ReopenAs(unsigned codePage);
    void ConvertTo(TextEncoding encoding);
    void ConvertTo(LineEnding ending);
    // See LanguageDefinition and LanguageChoices. Empty: recognize it.
    void ChooseLanguage(const std::wstring& language);

    // Shows live what is added to the file, or stops that. The text cannot be edited meanwhile.
    void Follow(bool isFollowed);
    void DeclineFollowing();

    // The user has returned to the window.
    void CheckFiles();

private:
    using Finished = std::function<void()>;

    [[nodiscard]] std::wstring NameForNew() const;
    DocumentRef Create(std::wstring path);
    void ConnectEditor(const DocumentRef& document);
    void Add(RestoredSession session);
    // Tells the window, and reads the active document if that has not happened yet.
    void ReportChange();
    void Close(const DocumentRef& document);
    void Close(const std::vector<DocumentRef>& documents);
    void Remove(const DocumentRef& document);
    void ChangeGroupOf(size_t tab, int group);
    // Of every tab.
    [[nodiscard]] std::vector<int> GroupNumbers() const;
    void RemoveEmptyGroups();
    void Show(const DocumentRef& document, LoadedDocument loaded);
    winrt::fire_and_forget Load(DocumentRef document, std::optional<unsigned> codePage, Finished loaded);
    // Runs loaded as soon as the text is there.
    void OpenOne(const std::wstring& path, std::function<void(EditorView&)> loaded);
    // After reading, saving under another name, or choosing.
    void UpdateLanguage(Document& document) const;
    void ReportUnread(const Document& document, const slipway::FileError& error,
                      std::optional<unsigned> codePage);
    // Asks for a path if there is none. saved runs only if everything has worked.
    void Save(const DocumentRef& document, Finished saved);
    void SaveAs(const DocumentRef& document, Finished saved);
    winrt::fire_and_forget Write(DocumentRef document, std::wstring path,
                                 std::optional<slipway::FileStamp> expected, Finished saved);
    void TakeSaved(const DocumentRef& document, const std::wstring& path, const slipway::FileStamp& stamp,
                   bool isTextUnchanged);
    void AskAboutLoss(const DocumentRef& document, const std::string& text, size_t position,
                      std::function<void()> saveAsUtf8);
    void FileChanged(const std::wstring& path, const std::optional<slipway::FileStamp>& stamp);
    void Reload(const DocumentRef& document);
    void ShowLog(const std::wstring& path);

    slipway::RecentFiles& m_recentFiles;
    LanguageChoices& m_languages;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    // Empty without a window.
    winrt::Microsoft::UI::Xaml::XamlRoot m_root{nullptr};
    std::vector<LaunchRequest> m_waitingRequests;
    RestoredSession m_waitingSession;
    DocumentQuestions m_questions;
    std::function<void()> m_changed;
    std::function<void()> m_caretMoved;
    std::function<void(int)> m_zoomed;
    std::function<void(winrt::Windows::Foundation::Point)> m_menuRequested;
    slipway::TabList<DocumentRef> m_documents;
    std::vector<slipway::TabGroup> m_groups;
    // Last members: their threads use the others.
    FileWatcher m_watcher;
    LogFollower m_follower;
};

} // namespace tystie
