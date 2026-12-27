#pragma once

#include "Documents/DocumentLoader.h"
#include "Documents/FileWatcher.h"
#include "Platform/LaunchRequest.h"
#include "Slipway.Core/Domain/TabList.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/Document.h"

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
    DocumentsViewModel(slipway::RecentFiles& recentFiles, slipway::Notices& notices,
                       slipway::ErrorReporter& errors);
    DocumentsViewModel(const DocumentsViewModel&) = delete;
    DocumentsViewModel& operator=(const DocumentsViewModel&) = delete;

    // For a window that has been loaded. changed runs whenever tabs or their state have changed. A new window
    // gets new editors with the same texts.
    void Connect(winrt::Microsoft::UI::Xaml::XamlRoot const& root, DocumentQuestions questions,
                 std::function<void()> changed, std::function<void()> caretMoved,
                 std::function<void(winrt::Windows::Foundation::Point)> menuRequested);
    void Disconnect();

    [[nodiscard]] const slipway::TabList<DocumentRef>& All() const noexcept;
    [[nodiscard]] const Document& Active() const noexcept;

    void AddNew();
    // Files that are already open only become active. Without a window, they wait for it.
    void Open(const LaunchRequest& request);
    void Activate(size_t tab);
    void ActivateNext();
    void ActivatePrevious();
    // Asks before changes get lost.
    void Close(size_t tab);
    void CloseActive();
    // Whether the window may close. Otherwise the user is asked, and closeWindow runs once that is settled.
    [[nodiscard]] bool MayClose(std::function<void()> closeWindow);

    void Save();
    void SaveAs();
    void ReopenAs(unsigned codePage);
    void ConvertTo(TextEncoding encoding);
    void ConvertTo(LineEnding ending);

    // The user has returned to the window.
    void CheckFiles();

private:
    using Finished = std::function<void()>;

    DocumentRef Create(std::wstring path);
    void ConnectEditor(const DocumentRef& document);
    void Remove(const DocumentRef& document);
    void Show(const DocumentRef& document, LoadedDocument loaded);
    winrt::fire_and_forget Load(DocumentRef document, std::optional<unsigned> codePage,
                                std::optional<size_t> line, Finished loaded);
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

    slipway::RecentFiles& m_recentFiles;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    // Empty without a window.
    winrt::Microsoft::UI::Xaml::XamlRoot m_root{nullptr};
    std::vector<LaunchRequest> m_waitingRequests;
    DocumentQuestions m_questions;
    std::function<void()> m_changed;
    std::function<void()> m_caretMoved;
    std::function<void(winrt::Windows::Foundation::Point)> m_menuRequested;
    slipway::TabList<DocumentRef> m_documents;
    size_t m_createdDocuments{};
    // Last member: its thread uses the others.
    FileWatcher m_watcher;
};

} // namespace tystie
