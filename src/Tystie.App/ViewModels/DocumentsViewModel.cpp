#include "pch.h"
#include "ViewModels/DocumentsViewModel.h"

#include "Documents/EncodingNames.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Composition/UiThread.h"

namespace tystie
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Documents";

// The character at position, which is where one starts.
std::wstring CharacterAt(const std::string& text, size_t position)
{
    size_t end = position + 1;
    while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
    {
        ++end;
    }
    return slipway::FromUtf8(std::string_view{text}.substr(position, end - position)).value();
}

// Runs work on a background thread. The UI thread gets the result, or the exception, by calling what this
// returns. Everything that is cleaned up on the way belongs to the UI thread.
template <typename Work> auto Attempt(Work work)
{
    using Outcome = decltype(work());
    std::packaged_task<Outcome()> task{std::move(work)};
    std::shared_future<Outcome> outcome = task.get_future().share();
    task();
    return [outcome = std::move(outcome)] { return outcome.get(); };
}

// Nothing is written if a character does not exist in the encoding. Then its position is returned.
std::variant<size_t, slipway::Result<slipway::WrittenFile>> EncodeAndWrite(
    const std::string& text, TextEncoding encoding, const std::wstring& path,
    const std::optional<slipway::FileStamp>& expected)
{
    const EncodedText encoded = Encode(text, encoding);
    if (encoded.firstLoss)
    {
        return *encoded.firstLoss;
    }
    return slipway::WriteFileSafely(path, encoded.bytes, expected);
}

} // namespace

DocumentsViewModel::DocumentsViewModel(slipway::RecentFiles& recentFiles, slipway::Notices& notices,
                                       slipway::ErrorReporter& errors)
    : m_recentFiles{recentFiles}, m_notices{notices}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_watcher{[this](const std::wstring& path, const std::optional<slipway::FileStamp>& stamp) {
                    slipway::PostToUiThread(m_dispatcher, [this, path, stamp] {
                        m_errors.Guard(ErrorContext, [&] { FileChanged(path, stamp); });
                    });
                },
                [this] { m_errors.ReportCurrentException(L"Watching files"); }}
{
}

void DocumentsViewModel::Connect(winrt::Microsoft::UI::Xaml::XamlRoot const& root,
                                 DocumentQuestions questions, std::function<void()> changed,
                                 std::function<void()> caretMoved,
                                 std::function<void(winrt::Windows::Foundation::Point)> menuRequested)
{
    m_root = root;
    m_questions = std::move(questions);
    m_changed = std::move(changed);
    m_caretMoved = std::move(caretMoved);
    m_menuRequested = std::move(menuRequested);
    // Elements belong to one window.
    for (const DocumentRef& document : m_documents.All())
    {
        document->editor = std::make_unique<EditorView>(*document->editor, m_root, m_errors);
        ConnectEditor(document);
    }
    if (m_documents.All().empty())
    {
        AddNew();
    }
    for (const LaunchRequest& request : std::exchange(m_waitingRequests, {}))
    {
        Open(request);
    }
}

void DocumentsViewModel::Disconnect()
{
    for (const DocumentRef& document : m_documents.All())
    {
        document->editor->Connect({});
        // Whatever the old window has asked will not be answered any more.
        document->isAsking = false;
    }
    m_root = nullptr;
    m_questions = {};
    m_changed = [] {};
    m_caretMoved = [] {};
    m_menuRequested = [](auto&&) {};
}

const slipway::TabList<DocumentRef>& DocumentsViewModel::All() const noexcept
{
    return m_documents;
}

const Document& DocumentsViewModel::Active() const noexcept
{
    return *m_documents.Active();
}

DocumentRef DocumentsViewModel::Create(std::wstring path)
{
    const auto document = std::make_shared<Document>();
    document->name = path.empty() ? CurrentTexts().untitled(++m_createdDocuments) : slipway::NameIn(path);
    document->path = std::move(path);
    document->editor = std::make_unique<EditorView>(m_root, m_errors);
    document->editor->NewLines(document->lineEnding);
    ConnectEditor(document);
    m_documents.Add(document);
    m_documents.Activate(document);
    return document;
}

void DocumentsViewModel::ConnectEditor(const DocumentRef& document)
{
    document->editor->Connect({.modifiedChanged = [this] { m_changed(); },
                               .caretMoved = [this] { m_caretMoved(); },
                               .menuRequested = [this](auto point) { m_menuRequested(point); }});
}

void DocumentsViewModel::AddNew()
{
    Create({});
    m_changed();
}

void DocumentsViewModel::Open(const LaunchRequest& request)
{
    if (!m_root)
    {
        m_waitingRequests.push_back(request);
        return;
    }
    std::optional<size_t> line = request.line;
    for (const std::wstring& path : request.files)
    {
        const auto known = std::ranges::find_if(m_documents.All(), [&path](const DocumentRef& document) {
            return slipway::IsSamePath(document->path, path);
        });
        if (known != m_documents.All().end())
        {
            m_documents.Activate(*known);
            if (line)
            {
                m_documents.Active()->editor->GoToLine(*line);
            }
        }
        else
        {
            // The empty text that the program starts with is not needed any more.
            const DocumentRef unused = !m_documents.All().empty() && m_documents.Active()->IsUntouched()
                                           ? m_documents.Active()
                                           : nullptr;
            Load(Create(path), std::nullopt, line, [this, path] { m_recentFiles.Add(path); });
            if (unused)
            {
                m_documents.Remove(unused);
            }
        }
        line.reset();
    }
    m_changed();
}

void DocumentsViewModel::Activate(size_t tab)
{
    m_documents.Activate(m_documents.All()[tab]);
    m_changed();
}

void DocumentsViewModel::ActivateNext()
{
    m_documents.Activate(DocumentRef{m_documents.Next()});
    m_changed();
}

void DocumentsViewModel::ActivatePrevious()
{
    m_documents.Activate(DocumentRef{m_documents.Previous()});
    m_changed();
}

void DocumentsViewModel::Close(size_t tab)
{
    const DocumentRef document = m_documents.All()[tab];
    if (!document->HasUnsavedChanges())
    {
        Remove(document);
        return;
    }
    m_questions.unsaved(
        *document, [this, document] { Save(document, [this, document] { Remove(document); }); },
        [this, document] { Remove(document); });
}

void DocumentsViewModel::CloseActive()
{
    Close(m_documents.IndexOf(m_documents.Active()).value());
}

bool DocumentsViewModel::MayClose(std::function<void()> closeWindow)
{
    const auto unsaved = std::ranges::find_if(
        m_documents.All(), [](const DocumentRef& document) { return document->HasUnsavedChanges(); });
    if (unsaved == m_documents.All().end())
    {
        return true;
    }
    const DocumentRef document = *unsaved;
    // The user has to see what the question is about.
    m_documents.Activate(document);
    m_changed();
    const auto goOn = [this, document, closeWindow = std::move(closeWindow)] {
        Remove(document);
        closeWindow();
    };
    m_questions.unsaved(*document, [this, document, goOn] { Save(document, goOn); }, goOn);
    return false;
}

void DocumentsViewModel::Remove(const DocumentRef& document)
{
    if (!m_documents.Remove(document))
    {
        return;
    }
    if (!document->path.empty())
    {
        m_watcher.Forget(document->path);
    }
    if (m_documents.All().empty())
    {
        Create({});
    }
    m_changed();
}

void DocumentsViewModel::Show(const DocumentRef& document, LoadedDocument loaded)
{
    document->editor->Text(loaded.text);
    document->encoding = loaded.encoding;
    document->lineEnding = loaded.lineEndings.MostFrequent().value_or(LineEnding::Windows);
    document->hasMixedLineEndings = loaded.lineEndings.IsMixed();
    document->editor->NewLines(document->lineEnding);
    document->stamp = loaded.stamp;
    document->isFormatChanged = false;
    m_watcher.Watch(document->path, loaded.stamp);
}

winrt::fire_and_forget DocumentsViewModel::Load(DocumentRef document, std::optional<unsigned> codePage,
                                                std::optional<size_t> line, Finished loaded)
{
    try
    {
        document->isBusy = true;
        // Whatever is typed now would disappear.
        document->editor->Lock(true);
        std::stop_source stop;
        std::shared_ptr<slipway::RunningWork> work = m_notices.ShowWork(
            CurrentTexts().opening(document->name), [stop]() mutable { stop.request_stop(); });
        const std::wstring path = document->path;
        const auto dispatcher = m_dispatcher;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        // Weak: the card has to disappear as soon as this function ends.
        const LoadProgress progress = [dispatcher, weakWork = std::weak_ptr{work}](double share) {
            slipway::PostToUiThread(dispatcher, [weakWork, share] {
                if (const auto running = weakWork.lock())
                {
                    running->Report(share, {});
                }
            });
        };
        const auto outcome =
            Attempt([&] { return LoadDocument(path, codePage, progress, stop.get_token()); });

        co_await uiThread;
        work.reset();
        document->isBusy = false;
        document->editor->Lock(false);
        const bool isNew = !document->stamp;
        if (!m_documents.IndexOf(document))
        {
            // Closed in the meantime.
            co_return;
        }
        slipway::Result<LoadedDocument> result = outcome();
        if (result.HasValue())
        {
            Show(document, std::move(result).Value());
            if (line)
            {
                document->editor->GoToLine(*line);
            }
            m_changed();
            loaded();
            co_return;
        }
        if (result.Error().kind == slipway::FileErrorKind::NotFound)
        {
            m_recentFiles.Remove(path);
        }
        if (isNew)
        {
            Remove(document);
        }
        ReportUnread(*document, result.Error(), codePage);
    }
    catch (...)
    {
        document->isBusy = false;
        m_errors.ReportCurrentException(L"Opening a file");
    }
}

void DocumentsViewModel::ReportUnread(const Document& document, const slipway::FileError& error,
                                      std::optional<unsigned> codePage)
{
    const Texts& texts = CurrentTexts();
    std::wstring reason = error.Message();
    if (error.kind == slipway::FileErrorKind::Cancelled)
    {
        return;
    }
    if (error.kind == slipway::FileErrorKind::Unsupported)
    {
        reason = texts.tooLarge();
    }
    else if (error.kind == slipway::FileErrorKind::Damaged)
    {
        reason = texts.notReadable(NameOf({codePage.value_or(TextEncoding::Utf8), false}));
    }
    m_notices.Show(std::format(L"{} {}", texts.notOpened(document.name), reason));
}

void DocumentsViewModel::Save()
{
    Save(m_documents.Active(), [] {});
}

void DocumentsViewModel::SaveAs()
{
    SaveAs(m_documents.Active(), [] {});
}

void DocumentsViewModel::Save(const DocumentRef& document, Finished saved)
{
    if (document->path.empty())
    {
        SaveAs(document, std::move(saved));
        return;
    }
    Write(document, document->path, document->stamp, std::move(saved));
}

void DocumentsViewModel::SaveAs(const DocumentRef& document, Finished saved)
{
    m_questions.savePath(*document, [this, document, saved = std::move(saved)](std::wstring path) {
        // The dialog has already asked whether the file may be replaced.
        const slipway::Result<slipway::FileStamp> existing = slipway::StampOf(path);
        Write(document, std::move(path),
              existing.HasValue() ? std::optional{existing.Value()} : std::optional<slipway::FileStamp>{},
              std::move(saved));
    });
}

winrt::fire_and_forget DocumentsViewModel::Write(DocumentRef document, std::wstring path,
                                                 std::optional<slipway::FileStamp> expected, Finished saved)
{
    if (document->isBusy)
    {
        co_return;
    }
    try
    {
        document->isBusy = true;
        const std::string text = document->editor->Text();
        const uint64_t version = document->editor->Version();
        const TextEncoding encoding = document->encoding;
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();

        const auto outcome = Attempt([&] { return EncodeAndWrite(text, encoding, path, expected); });

        co_await uiThread;
        document->isBusy = false;
        const std::variant<size_t, slipway::Result<slipway::WrittenFile>> result = outcome();
        if (const auto* firstLoss = std::get_if<size_t>(&result))
        {
            AskAboutLoss(document, text, *firstLoss, [this, document, path, expected, saved] {
                document->encoding = {TextEncoding::Utf8, false};
                document->isFormatChanged = true;
                m_changed();
                Write(document, path, expected, saved);
            });
            co_return;
        }
        const auto& written = std::get<slipway::Result<slipway::WrittenFile>>(result);
        if (written.HasValue())
        {
            const slipway::WrittenFile& file = written.Value();
            TakeSaved(document, path, file.stamp, document->editor->Version() == version);
            if (file.leftover)
            {
                m_notices.Show(CurrentTexts().oldFileRemains(*file.leftover));
            }
            // More text may have been typed meanwhile, which must not get lost either.
            if (!document->HasUnsavedChanges())
            {
                saved();
            }
            co_return;
        }
        const slipway::FileError& error = written.Error();
        if (error.kind == slipway::FileErrorKind::AlreadyExists)
        {
            m_questions.overwrite(*document, [this, document, path, saved] {
                const slipway::Result<slipway::FileStamp> existing = slipway::StampOf(path);
                Write(document, path,
                      existing.HasValue() ? std::optional{existing.Value()}
                                          : std::optional<slipway::FileStamp>{},
                      saved);
            });
            co_return;
        }
        m_notices.Show(std::format(L"{} {}", CurrentTexts().notSaved(slipway::NameIn(path)), error.Message()),
                       slipway::Notices::Action{CurrentTexts().saveAs(),
                                                [this, document, saved] { SaveAs(document, saved); }});
    }
    catch (...)
    {
        document->isBusy = false;
        m_errors.ReportCurrentException(L"Saving a file");
    }
}

void DocumentsViewModel::TakeSaved(const DocumentRef& document, const std::wstring& path,
                                   const slipway::FileStamp& stamp, bool isTextUnchanged)
{
    if (!document->path.empty() && !slipway::IsSamePath(document->path, path))
    {
        m_watcher.Forget(document->path);
    }
    document->path = path;
    document->name = slipway::NameIn(path);
    document->stamp = stamp;
    document->isFormatChanged = false;
    if (isTextUnchanged)
    {
        document->editor->MarkSaved();
    }
    if (m_documents.IndexOf(document))
    {
        m_watcher.Watch(path, stamp);
    }
    m_recentFiles.Add(path);
    m_changed();
}

void DocumentsViewModel::AskAboutLoss(const DocumentRef& document, const std::string& text, size_t position,
                                      std::function<void()> saveAsUtf8)
{
    const LineEndingCounts before = CountLineEndings(std::string_view{text}.substr(0, position));
    m_questions.characterLost(*document, CharacterAt(text, position),
                              before.windows + before.unix + before.classicMac + 1, std::move(saveAsUtf8));
}

void DocumentsViewModel::ReopenAs(unsigned codePage)
{
    const DocumentRef document = m_documents.Active();
    if (document->path.empty() || document->isBusy)
    {
        return;
    }
    const auto reopen = [this, document, codePage] { Load(document, codePage, std::nullopt, [] {}); };
    if (document->HasUnsavedChanges())
    {
        m_questions.reopen(*document, reopen);
    }
    else
    {
        reopen();
    }
}

void DocumentsViewModel::ConvertTo(TextEncoding encoding)
{
    Document& document = *m_documents.Active();
    if (document.encoding != encoding)
    {
        document.encoding = encoding;
        document.isFormatChanged = true;
        m_changed();
    }
}

void DocumentsViewModel::ConvertTo(LineEnding ending)
{
    Document& document = *m_documents.Active();
    document.lineEnding = ending;
    document.hasMixedLineEndings = false;
    document.editor->ConvertLineEndings(ending);
    m_changed();
}

void DocumentsViewModel::CheckFiles()
{
    m_watcher.CheckNow();
}

void DocumentsViewModel::FileChanged(const std::wstring& path, const std::optional<slipway::FileStamp>& stamp)
{
    const auto found = std::ranges::find_if(m_documents.All(), [&path](const DocumentRef& document) {
        return slipway::IsSamePath(document->path, path);
    });
    // While the file is written, its new state is our own. The watcher learns about it afterwards.
    if (found == m_documents.All().end() || (*found)->isBusy || (*found)->stamp == stamp)
    {
        return;
    }
    const DocumentRef document = *found;
    if (!stamp)
    {
        // Only the text is left.
        document->isFormatChanged = true;
        m_notices.Show(CurrentTexts().gone(document->name));
        m_changed();
        return;
    }
    if (!document->HasUnsavedChanges())
    {
        Reload(document);
        return;
    }
    if (document->isAsking)
    {
        return;
    }
    document->isAsking = true;
    m_documents.Activate(document);
    m_changed();
    m_questions.changedOutside(
        *document,
        [document, stamp] {
            // The user knows about this state, so saving may replace it.
            document->stamp = stamp;
            document->isFormatChanged = true;
        },
        [this, document] { Reload(document); }, [document] { document->isAsking = false; });
}

void DocumentsViewModel::Reload(const DocumentRef& document)
{
    Load(document, document->encoding.codePage, std::nullopt,
         [this, document] { m_notices.Show(CurrentTexts().reloaded(document->name)); });
}

} // namespace tystie
