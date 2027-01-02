#include "pch.h"
#include "ViewModels/DocumentsViewModel.h"

#include "Documents/EncodingNames.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Composition/UiThread.h"
#include "ViewModels/Attempt.h"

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

DocumentsViewModel::DocumentsViewModel(slipway::RecentFiles& recentFiles, LanguageChoices& languages,
                                       slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_recentFiles{recentFiles}, m_languages{languages}, m_notices{notices}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_watcher{[this](const std::wstring& path, const std::optional<slipway::FileStamp>& stamp) {
                    slipway::PostToUiThread(m_dispatcher, [this, path, stamp] {
                        m_errors.Guard(ErrorContext, [&] { FileChanged(path, stamp); });
                    });
                },
                [this] { m_errors.ReportCurrentException(L"Watching files"); }},
      m_follower{[this](const std::wstring& path) {
                     slipway::PostToUiThread(m_dispatcher, [this, path] {
                         m_errors.Guard(ErrorContext, [&] { ShowLog(path); });
                     });
                 },
                 [this] { m_errors.ReportCurrentException(L"Following logs"); }}
{
}

void DocumentsViewModel::Connect(winrt::Microsoft::UI::Xaml::XamlRoot const& root,
                                 DocumentQuestions questions, std::function<void()> changed,
                                 std::function<void()> caretMoved, std::function<void(int)> zoomed,
                                 std::function<void(winrt::Windows::Foundation::Point)> menuRequested)
{
    m_root = root;
    m_questions = std::move(questions);
    m_changed = std::move(changed);
    m_caretMoved = std::move(caretMoved);
    m_zoomed = std::move(zoomed);
    m_menuRequested = std::move(menuRequested);
    // Elements belong to one window.
    for (const DocumentRef& document : m_documents.All())
    {
        document->editor = std::make_unique<EditorView>(*document->editor, m_root, m_errors);
        ConnectEditor(document);
    }
    Add(std::exchange(m_waitingSession, {}));
    if (m_documents.All().empty())
    {
        AddNew();
    }
    for (const LaunchRequest& request : std::exchange(m_waitingRequests, {}))
    {
        Open(request);
    }
    ReportChange();
}

void DocumentsViewModel::Restore(RestoredSession session)
{
    WI_ASSERT(!m_root);
    m_waitingSession = std::move(session);
}

void DocumentsViewModel::Add(RestoredSession session)
{
    m_groups = std::move(session.groups);
    for (RestoredTab& restored : session.tabs)
    {
        SessionTab& tab = restored.tab;
        const DocumentRef document = Create(tab.path);
        document->encoding = tab.encoding;
        document->lineEnding = tab.lineEnding;
        document->editor->NewLines(tab.lineEnding);
        document->chosenLanguage = tab.language;
        document->look = tab.look;
        document->group = tab.group;
        if (!restored.text)
        {
            document->waitingPlace = tab.place;
            continue;
        }
        document->stamp = tab.stamp;
        if (tab.path.empty() && !tab.name.empty())
        {
            document->name = tab.name;
        }
        document->editor->Text(*restored.text);
        document->editor->Place(tab.place);
        document->hasMixedLineEndings = CountLineEndings(*restored.text).IsMixed();
        UpdateLanguage(*document);
        // The text is not in the file.
        document->isFormatChanged = true;
        document->backup = tab.backup;
        document->backupVersion = document->editor->Version();
        if (tab.stamp)
        {
            // Notices as well if the file was changed or deleted meanwhile, and then asks.
            m_watcher.Watch(tab.path, *tab.stamp);
        }
    }
    if (session.active < session.tabs.size())
    {
        m_documents.Activate(DocumentRef{m_documents.All()[session.active]});
    }
}

void DocumentsViewModel::ReportChange()
{
    RemoveEmptyGroups();
    const DocumentRef document = m_documents.Active();
    if (const auto place = std::exchange(document->waitingPlace, std::nullopt))
    {
        // Until it is read, this is what the session knows about it.
        const std::optional<unsigned> codePage = document->encoding.codePage;
        Load(document, codePage, [document, place] { document->editor->Place(*place); });
    }
    m_changed();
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
    m_zoomed = [](int) {};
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

const LanguageCatalog& DocumentsViewModel::Languages() const noexcept
{
    return m_languages.Catalog();
}

std::wstring DocumentsViewModel::NameForNew() const
{
    for (size_t number = 1;; ++number)
    {
        std::wstring name = CurrentTexts().untitled(number);
        if (std::ranges::none_of(m_documents.All(),
                                 [&name](const DocumentRef& document) { return document->name == name; }))
        {
            return name;
        }
    }
}

DocumentRef DocumentsViewModel::Create(std::wstring path)
{
    const auto document = std::make_shared<Document>();
    document->name = path.empty() ? NameForNew() : slipway::NameIn(path);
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
                               .zoomed = [this](int zoom) { m_zoomed(zoom); },
                               .menuRequested = [this](auto point) { m_menuRequested(point); }});
}

void DocumentsViewModel::AddNew()
{
    Create({});
    ReportChange();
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
        OpenOne(path, [line](EditorView& editor) {
            if (line)
            {
                editor.GoToLine(*line);
            }
        });
        line.reset();
    }
    ReportChange();
}

void DocumentsViewModel::OpenAt(const std::wstring& path, TextRange range)
{
    OpenOne(path, [range](EditorView& editor) {
        const size_t start = std::min(range.start, editor.Size());
        editor.Select({start, std::min(range.length, editor.Size() - start)});
        editor.Focus();
    });
    ReportChange();
}

DocumentRef DocumentsViewModel::Find(const std::wstring& path) const
{
    const auto found = std::ranges::find_if(m_documents.All(), [&path](const DocumentRef& document) {
        return slipway::IsSamePath(document->path, path);
    });
    return found != m_documents.All().end() && !(*found)->waitingPlace && !(*found)->isBusy ? *found
                                                                                            : nullptr;
}

void DocumentsViewModel::OpenOne(const std::wstring& path, std::function<void(EditorView&)> loaded)
{
    const auto known = std::ranges::find_if(m_documents.All(), [&path](const DocumentRef& document) {
        return slipway::IsSamePath(document->path, path);
    });
    if (known != m_documents.All().end())
    {
        const DocumentRef document = *known;
        m_documents.Activate(document);
        if (const auto place = std::exchange(document->waitingPlace, std::nullopt))
        {
            Load(document, std::nullopt, [document, place, loaded = std::move(loaded)] {
                document->editor->Place(*place);
                loaded(*document->editor);
            });
        }
        else
        {
            loaded(*document->editor);
        }
        return;
    }
    // The empty text that the program starts with is not needed any more.
    const DocumentRef unused =
        !m_documents.All().empty() && m_documents.Active()->IsUntouched() ? m_documents.Active() : nullptr;
    const DocumentRef document = Create(path);
    Load(document, std::nullopt, [this, document, loaded = std::move(loaded)] {
        loaded(*document->editor);
        m_recentFiles.Add(document->path);
    });
    if (unused)
    {
        m_documents.Remove(unused);
    }
}

void DocumentsViewModel::Activate(size_t tab)
{
    m_documents.Activate(m_documents.All()[tab]);
    ReportChange();
}

void DocumentsViewModel::ActivateNext()
{
    m_documents.Activate(DocumentRef{m_documents.Next()});
    ReportChange();
}

void DocumentsViewModel::ActivatePrevious()
{
    m_documents.Activate(DocumentRef{m_documents.Previous()});
    ReportChange();
}

const std::vector<slipway::TabGroup>& DocumentsViewModel::Groups() const noexcept
{
    return m_groups;
}

void DocumentsViewModel::ChangeLook(size_t tab, const slipway::TabLook& look)
{
    m_documents.All()[tab]->look = look;
    ReportChange();
}

int DocumentsViewModel::AddGroup(size_t tab, std::wstring name)
{
    const auto highest = std::ranges::max_element(m_groups, {}, &slipway::TabGroup::number);
    const int number = highest == m_groups.end() ? slipway::TabGroup::None + 1 : highest->number + 1;
    m_groups.push_back({.number = number, .name = std::move(name)});
    MoveToGroup(tab, number);
    return number;
}

void DocumentsViewModel::MoveToGroup(size_t tab, int group)
{
    ChangeGroupOf(tab, group);
    ReportChange();
}

void DocumentsViewModel::ChangeGroupOf(size_t tab, int group)
{
    const std::vector<int> groups = GroupNumbers();
    m_documents.All()[tab]->group = group;
    m_documents.Move(tab, slipway::PlaceInGroup(groups, tab, group));
}

std::vector<int> DocumentsViewModel::GroupNumbers() const
{
    std::vector<int> groups;
    std::ranges::transform(m_documents.All(), std::back_inserter(groups),
                           [](const DocumentRef& document) { return document->group; });
    return groups;
}

void DocumentsViewModel::Move(size_t tab, size_t place)
{
    m_documents.Move(tab, place);
    ReportChange();
}

void DocumentsViewModel::SettleGroup(size_t tab)
{
    m_documents.All()[tab]->group = slipway::GroupAfterDrag(GroupNumbers(), tab);
    ReportChange();
}

void DocumentsViewModel::ChangeGroup(const slipway::TabGroup& group)
{
    const auto known = std::ranges::find(m_groups, group.number, &slipway::TabGroup::number);
    // It may have disappeared while the user was choosing.
    if (known != m_groups.end())
    {
        *known = group;
        ReportChange();
    }
}

void DocumentsViewModel::DissolveGroup(int group)
{
    for (const DocumentRef& document : m_documents.All())
    {
        document->group = document->group == group ? slipway::TabGroup::None : document->group;
    }
    ReportChange();
}

void DocumentsViewModel::RemoveEmptyGroups()
{
    std::erase_if(m_groups, [this](const slipway::TabGroup& group) {
        return std::ranges::none_of(m_documents.All(), [&group](const DocumentRef& document) {
            return document->group == group.number;
        });
    });
}

void DocumentsViewModel::CloseGroup(int group)
{
    std::vector<DocumentRef> members;
    std::ranges::copy_if(m_documents.All(), std::back_inserter(members),
                         [group](const DocumentRef& document) { return document->group == group; });
    Close(members);
}

void DocumentsViewModel::CloseOthers(size_t tab)
{
    std::vector<DocumentRef> others = m_documents.All();
    others.erase(others.begin() + static_cast<std::ptrdiff_t>(tab));
    Close(others);
}

void DocumentsViewModel::Close(const std::vector<DocumentRef>& documents)
{
    // Those with changes ask one after the other.
    for (const DocumentRef& document : documents)
    {
        Close(document);
    }
}

void DocumentsViewModel::Close(size_t tab)
{
    // A copy, because the list changes meanwhile.
    Close(DocumentRef{m_documents.All()[tab]});
}

void DocumentsViewModel::Close(const DocumentRef& document)
{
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
    ReportChange();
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
        m_follower.Forget(document->path);
    }
    if (m_documents.All().empty())
    {
        Create({});
    }
    ReportChange();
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
    document->chosenLanguage = m_languages.ChosenFor(document->path);
    UpdateLanguage(*document);
    m_watcher.Watch(document->path, loaded.stamp);
}

void DocumentsViewModel::UpdateLanguage(Document& document) const
{
    document.language =
        m_languages.Find(document.chosenLanguage, document.path, document.editor->FirstCharacters());
    document.editor->Language(document.language);
}

winrt::fire_and_forget DocumentsViewModel::Load(DocumentRef document, std::optional<unsigned> codePage,
                                                Finished loaded)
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
            ReportChange();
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
    if (document->isFollowed)
    {
        return;
    }
    if (document->path.empty())
    {
        SaveAs(document, std::move(saved));
        return;
    }
    Write(document, document->path, document->stamp, std::move(saved));
}

void DocumentsViewModel::SaveAs(const DocumentRef& document, Finished saved)
{
    if (document->isFollowed)
    {
        return;
    }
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
                ReportChange();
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
    if (!slipway::IsSamePath(document->path, path))
    {
        document->path = path;
        document->name = slipway::NameIn(path);
        if (!document->chosenLanguage.empty())
        {
            m_languages.Choose(path, document->chosenLanguage);
        }
        UpdateLanguage(*document);
    }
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
    ReportChange();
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
    if (document->path.empty() || document->isBusy || document->isFollowed)
    {
        return;
    }
    const auto reopen = [this, document, codePage] { Load(document, codePage, [] {}); };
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
    if (!document.isFollowed && document.encoding != encoding)
    {
        document.encoding = encoding;
        document.isFormatChanged = true;
        ReportChange();
    }
}

void DocumentsViewModel::ConvertTo(LineEnding ending)
{
    Document& document = *m_documents.Active();
    if (document.isFollowed)
    {
        return;
    }
    document.lineEnding = ending;
    document.hasMixedLineEndings = false;
    document.editor->ConvertLineEndings(ending);
    ReportChange();
}

void DocumentsViewModel::ChooseLanguage(const std::wstring& language)
{
    Document& document = *m_documents.Active();
    document.chosenLanguage = language;
    if (!document.path.empty())
    {
        m_languages.Choose(document.path, language);
    }
    UpdateLanguage(document);
    ReportChange();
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
    if (found == m_documents.All().end() || (*found)->isBusy || (*found)->isFollowed ||
        (*found)->stamp == stamp)
    {
        return;
    }
    const DocumentRef document = *found;
    if (!stamp)
    {
        // Only the text is left.
        document->isFormatChanged = true;
        m_notices.Show(CurrentTexts().gone(document->name));
        ReportChange();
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
    ReportChange();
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
    Load(document, document->encoding.codePage,
         [this, document] { m_notices.Show(CurrentTexts().reloaded(document->name)); });
}

void DocumentsViewModel::Follow(bool isFollowed)
{
    const DocumentRef document = m_documents.Active();
    if (isFollowed)
    {
        if (!document->CanBeFollowed())
        {
            return;
        }
        document->isFollowed = true;
        document->editor->Lock(true);
        m_watcher.Forget(document->path);
        m_follower.Follow(document->path, document->encoding.codePage);
        ReportChange();
        return;
    }
    if (!document->isFollowed)
    {
        return;
    }
    document->isFollowed = false;
    document->isFollowingDeclined = true;
    m_follower.Forget(document->path);
    // What was shown may be incomplete. Only the file as a whole may be edited. If it cannot be read, the
    // text is all there is.
    document->isFormatChanged = true;
    Load(document, std::nullopt, [] {});
    ReportChange();
}

void DocumentsViewModel::DeclineFollowing()
{
    m_documents.Active()->isFollowingDeclined = true;
    ReportChange();
}

void DocumentsViewModel::ShowLog(const std::wstring& path)
{
    const auto found = std::ranges::find_if(m_documents.All(), [&path](const DocumentRef& document) {
        return document->isFollowed && slipway::IsSamePath(document->path, path);
    });
    if (found == m_documents.All().end())
    {
        return;
    }
    const DocumentRef document = *found;
    const LogUpdate update = m_follower.Take(path);
    if (update.startsOver)
    {
        document->editor->Lock(false);
        document->editor->Text({});
        document->editor->Lock(true);
        document->encoding = update.encoding;
        const LineEndingCounts endings = CountLineEndings(update.text);
        document->lineEnding = endings.MostFrequent().value_or(document->lineEnding);
        document->hasMixedLineEndings = endings.IsMixed();
    }
    if (!update.text.empty())
    {
        document->editor->Append(update.text);
    }
    if (update.error)
    {
        const std::wstring reason = update.error->kind == slipway::FileErrorKind::Unsupported
                                        ? std::wstring{CurrentTexts().tooLarge()}
                                        : update.error->Message();
        m_notices.Show(CurrentTexts().notFollowed(document->name, reason));
    }
    if (update.startsOver)
    {
        document->editor->ScrollToEnd();
        m_changed();
    }
}

} // namespace tystie
