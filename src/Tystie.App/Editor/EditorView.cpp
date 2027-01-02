#include "pch.h"
#include "Editor/EditorView.h"

#include "Language/Texts.h"
#include "Logs/LogClassifier.h"
#include "Platform/InstalledFonts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::WinUIEditor;

namespace
{

using Part = winrt::WinUIEditor::Element;

constexpr const wchar_t* ErrorContext = L"Editor";
// Measured: wrapping takes about 90 ms for each MB, again whenever the width of the window changes. Looking
// for the other bracket goes through the whole text as well.
constexpr size_t LargestFluidText = 4 * 1024 * 1024;
// How much of a log gets its colors at once. Measured: about 20 ms.
constexpr size_t ColoredPiece = 512 * 1024;
constexpr std::chrono::milliseconds ColoringPause{5};

// Numbers that Scintilla defines, see https://www.scintilla.org/ScintillaDoc.html.
constexpr uint64_t DefaultStyle = 32;
constexpr uint64_t LineNumberStyle = 33;
constexpr uint64_t LineNumberMargin = 0;
constexpr uint64_t SymbolMargin = 1;
constexpr uint64_t FoldMargin = 2;
constexpr uint64_t BraceStyle = 34;
constexpr uint64_t LonelyBraceStyle = 35;
constexpr uint64_t IndentationStyle = 37;
constexpr uint64_t WhitespaceDotSize = 2;
// The first ones that lexers do not use.
constexpr uint64_t MatchIndicator = 8;
constexpr uint64_t ScopeIndicator = 9;
constexpr uint64_t PartIndicator = 10;
// Of 255. The text has to stay readable.
constexpr int64_t MatchOpacity = 50;
constexpr int64_t MatchOutlineOpacity = 130;
constexpr int64_t SymbolMarginType = 0;
constexpr int64_t TextMarginType = 5;
// Behind whole lines.
constexpr int64_t TintOpacity = 28;
constexpr int64_t PartOpacity = 60;
// The markers for folding.
constexpr int64_t FoldMarkers = 0xFE000000;
constexpr int64_t NumberMarginType = 1;
constexpr int TextInserted = 1;
constexpr int TextDeleted = 2;
constexpr int BeforeInsertion = 0x400;
constexpr int BeforeDeletion = 0x800;
constexpr int64_t OutOfMemory = 2;
constexpr uint64_t ControlKey = 2 << 16;
// The user can scroll as wide as the longest line that was visible.
constexpr uint64_t FirstScrollWidth = 1;

// Flags are ordinary enumerations in this interface.
template <typename... Flags> uint64_t Combine(Flags... flags)
{
    return (static_cast<uint64_t>(flags) | ...);
}

int64_t ToColor(slipway::ColorValue color)
{
    return color.red | color.green << 8 | color.blue << 16;
}

int64_t ToColorWithAlpha(slipway::ColorValue color)
{
    return ToColor(color) | static_cast<int64_t>(color.alpha) << 24;
}

uint64_t ToMode(LineEnding ending)
{
    switch (ending)
    {
    case LineEnding::Windows:
        return static_cast<uint64_t>(EndOfLine::CrLf);
    case LineEnding::Unix:
        return static_cast<uint64_t>(EndOfLine::Lf);
    case LineEnding::ClassicMac:
        return static_cast<uint64_t>(EndOfLine::Cr);
    }
    FAIL_FAST();
}

// Lexilla is a part of the file with the control, but not of its interface.
int64_t CreateLexer(const char* name)
{
    using Function = void*(__stdcall*)(const char*);
    static const auto Create = reinterpret_cast<Function>(
        GetProcAddress(THROW_LAST_ERROR_IF_NULL(GetModuleHandleW(L"WinUIEditor.dll")), "CreateLexer"));
    THROW_LAST_ERROR_IF_NULL(Create);
    void* const lexer = Create(name);
    THROW_HR_IF_NULL_MSG(E_INVALIDARG, lexer, "There is no lexer %hs", name);
    return reinterpret_cast<int64_t>(lexer);
}

const char* FixedWidthFont()
{
    // Comes with Windows 11, or with the terminal.
    static const bool HasCascadia = IsFontInstalled(L"Cascadia Mono");
    return HasCascadia ? "Cascadia Mono" : "Consolas";
}

} // namespace

EditorView::EditorView(XamlRoot const& root, slipway::ErrorReporter& errors)
    : m_errors{errors}, m_coloring{m_control.DispatcherQueue().CreateTimer()}
{
    SetUp(root);
    AddHandlers();
}

EditorView::EditorView(const EditorView& previous, XamlRoot const& root, slipway::ErrorReporter& errors)
    : m_errors{errors}, m_language{previous.m_language}, m_view{previous.m_view},
      m_isLarge{previous.m_isLarge}, m_version{previous.m_version},
      m_coloring{m_control.DispatcherQueue().CreateTimer()}
{
    SetUp(root);
    // Scintilla deletes a text together with the last view that shows it.
    Send(Message::SetDocPointer, 0, previous.Send(Message::GetDocPointer));
    Place(previous.Place());
    AddHandlers();
}

EditorView::~EditorView()
{
    m_coloring.Stop();
    // The element may live a little longer.
    *m_events = {};
}

void EditorView::Connect(Events events)
{
    *m_events = std::move(events);
}

Controls::Control EditorView::Element() const
{
    return m_control;
}

int64_t EditorView::Send(Message message, uint64_t first, int64_t second) const
{
    // Scintilla also keeps errors from its own work, such as drawing. They must not stop something else, such
    // as saving the text. With too little memory, however, a part of the text may be missing.
    if (const int64_t status = TakeStatus(); status != 0)
    {
        THROW_HR_IF_MSG(E_OUTOFMEMORY, status == OutOfMemory, "Scintilla had too little memory");
        m_errors.Log(L"Editor", std::format(L"Scintilla reports {} before message {}", status,
                                            static_cast<int>(message)));
    }
    const int64_t result = m_control.SendMessage(message, first, second);
    if (const int64_t status = TakeStatus(); status != 0)
    {
        THROW_HR_MSG(status == OutOfMemory ? E_OUTOFMEMORY : E_FAIL, "Scintilla reports %lld for message %d",
                     status, static_cast<int>(message));
    }
    return result;
}

int64_t EditorView::TakeStatus() const
{
    const int64_t status = m_control.SendMessage(Message::GetStatus, 0, 0);
    if (status != 0)
    {
        m_control.SendMessage(Message::SetStatus, 0, 0);
    }
    return status;
}

void EditorView::SetUp(XamlRoot const& root)
{
    // Without its scroll bars, the control crashes as soon as the text changes. Usually they would only exist
    // once it is visible. Making them needs to know the scaling of the window.
    m_control.XamlRoot(root);
    m_control.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"EditorStyle"));
    WI_VERIFY(m_control.ApplyTemplate());
    Automation::AutomationProperties::SetName(m_control, CurrentTexts().editor());
    Send(Message::SetCodePage, TextEncoding::Utf8);
    // The menu of the program replaces the one of the control.
    Send(Message::UsePopUp, static_cast<uint64_t>(PopUp::Never));
    // Would swap two lines, which nobody expects.
    Send(Message::ClearCmdKey, static_cast<uint64_t>('T') | ControlKey);
    // Everything else would only cost time. The control needs what happens before a change for input methods.
    Send(Message::SetModEventMask, TextInserted | TextDeleted | BeforeInsertion | BeforeDeletion);
    Send(Message::SetScrollWidthTracking, true);
    Send(Message::SetScrollWidth, FirstScrollWidth);
    Send(Message::SetTabWidth, 4);
    Send(Message::SetWhitespaceSize, WhitespaceDotSize);
    Send(Message::SetMultipleSelection, true);
    Send(Message::SetAdditionalSelectionTyping, true);
    Send(Message::SetCaretLineVisibleAlways, true);
    Send(Message::SetMarginTypeN, LineNumberMargin, NumberMarginType);
    Send(Message::SetMarginWidthN, SymbolMargin, 0);
    Send(Message::SetMarginTypeN, FoldMargin, SymbolMarginType);
    Send(Message::SetMarginMaskN, FoldMargin, FoldMarkers);
    Send(Message::SetMarginSensitiveN, FoldMargin, true);
    Send(Message::SetAutomaticFold,
         Combine(AutomaticFold::Show, AutomaticFold::Click, AutomaticFold::Change));
    Send(Message::SetDefaultFoldDisplayText, 0, reinterpret_cast<int64_t>(" \xE2\x80\xA6 "));
    Send(Message::FoldDisplayTextSetStyle, static_cast<uint64_t>(FoldDisplayTextStyle::Standard));
    Send(Message::SetLayoutThreads, std::max(1u, std::thread::hardware_concurrency()));
    Send(Message::SetWrapIndentMode, static_cast<uint64_t>(WrapIndentMode::Same));
    // Otherwise a jump to the end of a long file would wait until everything before it has its colors.
    Send(Message::SetIdleStyling, static_cast<uint64_t>(IdleStyling::All));
    Send(Message::IndicSetStyle, MatchIndicator, static_cast<int64_t>(IndicatorStyle::StraightBox));
    Send(Message::IndicSetUnder, MatchIndicator, true);
    Send(Message::IndicSetAlpha, MatchIndicator, MatchOpacity);
    Send(Message::IndicSetOutlineAlpha, MatchIndicator, MatchOutlineOpacity);
    Send(Message::IndicSetStyle, ScopeIndicator, static_cast<int64_t>(IndicatorStyle::Hidden));
    Send(Message::IndicSetStyle, PartIndicator, static_cast<int64_t>(IndicatorStyle::StraightBox));
    Send(Message::IndicSetUnder, PartIndicator, true);
    Send(Message::IndicSetAlpha, PartIndicator, PartOpacity);
    Send(Message::IndicSetOutlineAlpha, PartIndicator, PartOpacity);
    Send(Message::SetMarginLeft, 0,
         static_cast<int64_t>(slipway::ThemeResource<double>(L"EditorTextMargin")));
    // Would cut off the background of the current line.
    Send(Message::SetMarginRight, 0, 0);
}

void EditorView::AddHandlers()
{
    m_coloring.Interval(ColoringPause);
    m_coloring.IsRepeating(false);
    m_coloring.Tick([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            if (IsLog())
            {
                ColorLog(static_cast<size_t>(Send(Message::GetEndStyled)) + ColoredPiece);
            }
        });
    });
    const auto guarded = [&errors = m_errors, events = m_events](auto action) {
        return [&errors, events, action](auto&&, auto const& args) {
            errors.Guard(ErrorContext, [&] { action(*events, args); });
        };
    };
    const auto reportModified = guarded([](const Events& events, auto const&) {
        if (events.modifiedChanged)
        {
            events.modifiedChanged();
        }
    });
    const Editor editor = m_control.Editor();
    editor.SavePointLeft(reportModified);
    editor.SavePointReached(reportModified);
    editor.UpdateUI(guarded([this](const Events& events, UpdateUIEventArgs const& args) {
        MatchBraces();
        MarkVisibleMatches();
        if (events.caretMoved)
        {
            events.caretMoved();
        }
        constexpr int Scrolling = static_cast<int>(Update::VScroll) | static_cast<int>(Update::HScroll);
        if (events.scrolled && (args.Updated() & Scrolling) != 0)
        {
            events.scrolled();
        }
    }));
    editor.Modified([version = m_version](auto&&, ModifiedEventArgs const& args) {
        if ((args.ModificationType() & (TextInserted | TextDeleted)) != 0)
        {
            ++*version;
        }
    });
    editor.StyleNeeded([this, &errors = m_errors](auto&&, StyleNeededEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            if (IsLog())
            {
                ColorLog(static_cast<size_t>(args.Position()));
            }
        });
    });
    editor.ZoomChanged(guarded([this](const Events& events, auto const&) {
        UpdateLineNumbers();
        if (events.zoomed)
        {
            events.zoomed(static_cast<int>(Send(Message::GetZoom)));
        }
    }));
    KeepFilesAway();
    m_control.ContextRequested([&errors = m_errors, events = m_events](
                                   auto const& sender, Input::ContextRequestedEventArgs const& args) {
        errors.Guard(ErrorContext, [&] {
            winrt::Windows::Foundation::Point point{};
            args.TryGetPosition(sender, point);
            if (events->menuRequested)
            {
                events->menuRequested(point);
                args.Handled(true);
            }
        });
    });
}

void EditorView::KeepFilesAway()
{
    // The control takes everything that is dropped for text. For files it fails, and the next message,
    // whatever it is, reports that. While files are above the control, it therefore accepts nothing, and they
    // belong to the window.
    const auto accept = [&errors = m_errors](auto accepts) {
        return winrt::box_value(
            DragEventHandler{[&errors, accepts](auto const& sender, DragEventArgs const& args) {
                errors.Guard(ErrorContext, [&] {
                    sender.template as<CodeEditorControl>().SendMessage(Message::SetDragDropEnabled,
                                                                        accepts(args), 0);
                });
            }});
    };
    const auto always = [](auto&&) { return true; };
    const auto unlessFiles = [](DragEventArgs const& args) {
        return !args.DataView().Contains(
            winrt::Windows::ApplicationModel::DataTransfer::StandardDataFormats::StorageItems());
    };
    m_control.AddHandler(UIElement::DragEnterEvent(), accept(unlessFiles), true);
    m_control.AddHandler(UIElement::DragOverEvent(), accept(unlessFiles), true);
    // Without this, the user could not drag text either.
    m_control.AddHandler(UIElement::DragLeaveEvent(), accept(always), true);
    m_control.AddHandler(UIElement::DropEvent(), accept(always), true);
}

void EditorView::Show(const SyntaxPalette& colors)
{
    m_colors = colors;
    const auto sizeInHundredths =
        static_cast<int64_t>(slipway::ThemeResource<double>(L"EditorFontSize") * 100);
    Send(Message::StyleSetFont, DefaultStyle, reinterpret_cast<int64_t>(FixedWidthFont()));
    Send(Message::StyleSetSizeFractional, DefaultStyle, sizeInHundredths);
    Send(Message::StyleSetFore, DefaultStyle, ToColor(colors.text));
    Send(Message::StyleSetBack, DefaultStyle, ToColor(colors.background));
    // Copies the default to all others.
    Send(Message::StyleClearAll);
    Send(Message::StyleSetFore, LineNumberStyle, ToColor(colors.lineNumbers));
    Send(Message::StyleSetBack, LineNumberStyle, ToColor(colors.background));
    const auto paint = [this](Part element, slipway::ColorValue color) {
        Send(Message::SetElementColour, static_cast<uint64_t>(element), ToColorWithAlpha(color));
    };
    for (const Part element : {Part::SelectionBack, Part::SelectionAdditionalBack,
                               Part::SelectionSecondaryBack, Part::SelectionInactiveBack})
    {
        paint(element, colors.selection);
    }
    paint(Part::WhiteSpace, colors.marks);
    Send(Message::StyleSetFore, IndentationStyle, ToColor(colors.marks));
    Send(Message::StyleSetBack, IndentationStyle, ToColor(colors.background));
    paint(Part::CaretLineBack, colors.currentLine);
    paint(Part::Caret, colors.caret);
    paint(Part::CaretAdditional, colors.caret);
    Send(Message::StyleSetFore, BraceStyle, ToColor(colors.caret));
    Send(Message::StyleSetBack, BraceStyle, ToColor(colors.selection));
    Send(Message::StyleSetFore, LonelyBraceStyle, ToColor(colors.error));
    Send(Message::IndicSetFore, MatchIndicator, ToColor(colors.caret));
    PaintLanguage();
    MarkFolds();
    ShowNotes();
    UpdateLineNumbers();
}

void EditorView::PaintLanguage() const
{
    if (!m_language)
    {
        return;
    }
    for (const auto& [style, role] : m_language->styles)
    {
        const auto color = m_colors.syntax.find(role);
        if (color != m_colors.syntax.end())
        {
            Send(Message::StyleSetFore, static_cast<uint64_t>(style), ToColor(color->second));
        }
    }
}

bool EditorView::IsLog() const
{
    return m_language && m_language->lexer == OwnLogLexer;
}

void EditorView::ColorLog(size_t end) const
{
    end = std::min(end, Size());
    // Only whole lines.
    auto line = static_cast<uint64_t>(
        Send(Message::LineFromPosition, static_cast<uint64_t>(Send(Message::GetEndStyled))));
    const auto start = static_cast<size_t>(Send(Message::PositionFromLine, line));
    const auto endLine = static_cast<uint64_t>(Send(Message::LineFromPosition, end)) + 1;
    const size_t stop =
        endLine < LineCount() ? static_cast<size_t>(Send(Message::PositionFromLine, endLine)) : Size();
    const std::string text = Text({start, stop - start});
    // Scintilla keeps a number for each line.
    LogLevel level =
        line == 0 ? LogLevel::None : static_cast<LogLevel>(Send(Message::GetLineState, line - 1));
    std::string styles(text.size(), '\0');
    for (size_t position = 0; position < text.size(); ++line)
    {
        const size_t next = std::min(text.find('\n', position), text.size() - 1) + 1;
        const LogLine found =
            ClassifyLogLine(std::string_view{text}.substr(position, next - position), level);
        level = found.level;
        // Most lines are information. Only their beginning has a color.
        const size_t length = level == LogLevel::Info ? found.levelEnd : next - position;
        std::fill_n(styles.begin() + static_cast<ptrdiff_t>(position), length, static_cast<char>(level));
        Send(Message::SetLineState, line, static_cast<int64_t>(level));
        position = next;
    }
    Send(Message::StartStyling, start);
    Send(Message::SetStylingEx, styles.size(), reinterpret_cast<int64_t>(styles.data()));
    if (stop < Size())
    {
        m_coloring.Start();
    }
}

void EditorView::MarkFolds() const
{
    const auto mark = [this](MarkerOutline marker, MarkerSymbol symbol) {
        const auto number = static_cast<uint64_t>(marker);
        Send(Message::MarkerDefine, number, static_cast<int64_t>(symbol));
        Send(Message::MarkerSetFore, number, ToColor(m_colors.lineNumbers));
        Send(Message::MarkerSetBack, number, ToColor(m_colors.lineNumbers));
    };
    for (const MarkerOutline marker : {MarkerOutline::FolderOpen, MarkerOutline::FolderOpenMid})
    {
        mark(marker, MarkerSymbol::ArrowDown);
    }
    for (const MarkerOutline marker : {MarkerOutline::Folder, MarkerOutline::FolderEnd})
    {
        mark(marker, MarkerSymbol::Arrow);
    }
    // No lines between the arrows.
    for (const MarkerOutline marker :
         {MarkerOutline::FolderSub, MarkerOutline::FolderMidTail, MarkerOutline::FolderTail})
    {
        mark(marker, MarkerSymbol::Empty);
    }
    Send(Message::SetFoldMarginColour, true, ToColor(m_colors.background));
    Send(Message::SetFoldMarginHiColour, true, ToColor(m_colors.background));
}

void EditorView::Show(const ViewSettings& view)
{
    if (m_view.folds && !view.folds)
    {
        // Folded lines could not be opened any more.
        FoldAll(false);
    }
    m_view = view;
    ApplyView();
}

void EditorView::ApplyView() const
{
    const ViewSettings& view = m_view;
    Send(Message::SetProperty, reinterpret_cast<uint64_t>("fold"),
         reinterpret_cast<int64_t>(view.folds ? "1" : "0"));
    Send(Message::SetMarginWidthN, FoldMargin,
         view.folds ? static_cast<int64_t>(slipway::ThemeResource<double>(L"EditorFoldMargin")) : 0);
    Send(Message::SetViewWS,
         static_cast<uint64_t>(view.showsWhitespace ? WhiteSpace::VisibleAlways : WhiteSpace::Invisible));
    Send(Message::SetIndentationGuides,
         static_cast<uint64_t>(view.showsIndentation ? IndentView::LookBoth : IndentView::None));
    // The rest of a long line begins below its first letter.
    Send(Message::SetWrapIndentMode, static_cast<uint64_t>(WrapIndentMode::Same));
    Send(Message::SetWrapMode, static_cast<uint64_t>(view.wraps && !m_isLarge ? Wrap::Word : Wrap::None));
    if (Send(Message::GetZoom) != view.zoom)
    {
        Send(Message::SetZoom, static_cast<uint64_t>(view.zoom));
    }
    UpdateLineNumbers();
    MatchBraces();
}

void EditorView::Language(const LanguageDefinition* language)
{
    m_language = language;
    // Scintilla deletes it.
    Send(Message::SetILexer, 0,
         language && !language->lexer.empty() && !IsLog() ? CreateLexer(language->lexer.c_str()) : 0);
    const auto setProperty = [this](const char* name, const char* value) {
        Send(Message::SetProperty, reinterpret_cast<uint64_t>(name), reinterpret_cast<int64_t>(value));
    };
    setProperty("fold", m_view.folds ? "1" : "0");
    setProperty("fold.compact", "0");
    setProperty("fold.comment", "1");
    setProperty("fold.preprocessor", "1");
    setProperty("fold.html", "1");
    if (language)
    {
        for (const auto& [name, value] : language->properties)
        {
            setProperty(name.c_str(), value.c_str());
        }
        for (size_t list = 0; list < language->keywords.size(); ++list)
        {
            Send(Message::SetKeyWords, list, reinterpret_cast<int64_t>(language->keywords[list].c_str()));
        }
    }
    Show(m_colors);
}

void EditorView::MatchBraces() const
{
    constexpr int64_t None = -1;
    const auto isBrace = [this](int64_t position) {
        const auto character = static_cast<char>(Send(Message::GetCharAt, static_cast<uint64_t>(position)));
        return character != 0 && std::string_view{"()[]{}"}.find(character) != std::string_view::npos;
    };
    const int64_t caret = Send(Message::GetCurrentPos);
    const int64_t brace = !m_view.matchesBraces || m_isLarge ? None
                          : caret > 0 && isBrace(caret - 1)  ? caret - 1
                          : isBrace(caret)                   ? caret
                                                             : None;
    const int64_t other = brace == None ? None : Send(Message::BraceMatch, static_cast<uint64_t>(brace));
    if (brace != None && other == None)
    {
        Send(Message::BraceBadLight, static_cast<uint64_t>(brace));
        return;
    }
    Send(Message::BraceHighlight, static_cast<uint64_t>(brace), other);
}

void EditorView::UpdateLineNumbers() const
{
    if (!m_notes.empty())
    {
        const auto widest =
            std::ranges::max_element(m_notes, {}, [](const LineNote& note) { return note.margin.size(); });
        const std::string text = widest->margin + "  ";
        Send(Message::SetMarginWidthN, LineNumberMargin,
             Send(Message::TextWidth, LineNumberStyle, reinterpret_cast<int64_t>(text.c_str())));
        return;
    }
    if (!m_view.showsLineNumbers)
    {
        Send(Message::SetMarginWidthN, LineNumberMargin, 0);
        return;
    }
    // One digit more than needed, so that the text rarely moves while typing.
    const std::string widest(std::max<size_t>(std::to_string(LineCount()).size() + 1, 4), '9');
    const int64_t width =
        Send(Message::TextWidth, LineNumberStyle, reinterpret_cast<int64_t>(widest.c_str()));
    Send(Message::SetMarginWidthN, LineNumberMargin, width);
}

void EditorView::Text(std::string_view text)
{
    // Before the text is there, otherwise it would be wrapped once.
    m_isLarge = text.size() > LargestFluidText;
    ApplyView();
    const CaretPlace caret = Caret();
    const int64_t firstLine = Send(Message::GetFirstVisibleLine);
    // There is nothing to undo behind the state of the file.
    Send(Message::SetUndoCollection, false);
    const auto restore =
        wil::scope_exit([this] { m_control.SendMessage(Message::SetUndoCollection, true, 0); });
    Send(Message::ClearAll);
    Send(Message::Allocate, text.size());
    Send(Message::AppendText, text.size(), reinterpret_cast<int64_t>(text.data()));
    Send(Message::EmptyUndoBuffer);
    Send(Message::SetSavePoint);
    GoToLine(caret.line);
    Send(Message::SetFirstVisibleLine, static_cast<uint64_t>(firstLine));
    UpdateLineNumbers();
}

void EditorView::Append(std::string_view text)
{
    const bool wasAtEnd = IsAtEnd();
    const bool wasLocked = IsLocked();
    Lock(false);
    Send(Message::SetUndoCollection, false);
    const auto restore = wil::scope_exit([this, wasLocked] {
        m_control.SendMessage(Message::SetUndoCollection, true, 0);
        m_control.SendMessage(Message::SetReadOnly, wasLocked, 0);
    });
    if (!m_isLarge && Size() + text.size() > LargestFluidText)
    {
        m_isLarge = true;
        ApplyView();
    }
    Send(Message::AppendText, text.size(), reinterpret_cast<int64_t>(text.data()));
    Send(Message::EmptyUndoBuffer);
    Send(Message::SetSavePoint);
    UpdateLineNumbers();
    if (IsLog())
    {
        m_coloring.Start();
    }
    if (wasAtEnd)
    {
        ScrollToEnd();
    }
}

bool EditorView::IsAtEnd() const
{
    const int64_t lines =
        Send(Message::VisibleFromDocLine, LineCount() - 1) + Send(Message::WrapCount, LineCount() - 1);
    return Send(Message::GetFirstVisibleLine) + Send(Message::LinesOnScreen) >= lines;
}

void EditorView::ScrollToEnd() const
{
    // Scintilla stops at the last possible one.
    Send(Message::SetFirstVisibleLine,
         static_cast<uint64_t>(Send(Message::VisibleFromDocLine, LineCount() - 1)));
}

std::string EditorView::Text() const
{
    const auto length = static_cast<size_t>(Send(Message::GetLength));
    const auto text = reinterpret_cast<const char*>(Send(Message::GetCharacterPointer));
    return {text, length};
}

std::string EditorView::Text(TextRange range) const
{
    const auto text = reinterpret_cast<const char*>(
        Send(Message::GetRangePointer, range.start, static_cast<int64_t>(range.length)));
    return {text, range.length};
}

std::string EditorView::FirstCharacters() const
{
    constexpr size_t Count = 256;
    return Text({0, std::min(Size(), Count)});
}

bool EditorView::IsEmpty() const
{
    return Size() == 0;
}

size_t EditorView::Size() const
{
    return static_cast<size_t>(Send(Message::GetLength));
}

bool EditorView::IsModified() const
{
    return Send(Message::GetModify) != 0;
}

void EditorView::MarkSaved() const
{
    Send(Message::SetSavePoint);
}

uint64_t EditorView::Version() const noexcept
{
    return *m_version;
}

void EditorView::Lock(bool isLocked) const
{
    Send(Message::SetReadOnly, isLocked);
}

bool EditorView::IsLocked() const
{
    return Send(Message::GetReadOnly) != 0;
}

void EditorView::NewLines(LineEnding ending) const
{
    Send(Message::SetEOLMode, ToMode(ending));
}

void EditorView::ConvertLineEndings(LineEnding ending) const
{
    NewLines(ending);
    Send(Message::ConvertEOLs, ToMode(ending));
}

bool EditorView::CanExecute(EditCommand command) const
{
    switch (command)
    {
    case EditCommand::Undo:
        return Send(Message::CanUndo) != 0;
    case EditCommand::Redo:
        return Send(Message::CanRedo) != 0;
    case EditCommand::Cut:
    case EditCommand::Delete:
        return !IsLocked() && Send(Message::GetSelectionEmpty) == 0;
    case EditCommand::Copy:
        return Send(Message::GetSelectionEmpty) == 0;
    case EditCommand::Paste:
        return Send(Message::CanPaste) != 0;
    case EditCommand::SelectAll:
        return !IsEmpty();
    }
    FAIL_FAST();
}

void EditorView::Execute(EditCommand command) const
{
    switch (command)
    {
    case EditCommand::Undo:
        Send(Message::Undo);
        return;
    case EditCommand::Redo:
        Send(Message::Redo);
        return;
    case EditCommand::Cut:
        Send(Message::Cut);
        return;
    case EditCommand::Copy:
        Send(Message::Copy);
        return;
    case EditCommand::Paste:
        Send(Message::Paste);
        return;
    case EditCommand::Delete:
        Send(Message::Clear);
        return;
    case EditCommand::SelectAll:
        Send(Message::SelectAll);
        return;
    }
    FAIL_FAST();
}

CaretPlace EditorView::Caret() const
{
    const int64_t position = Send(Message::GetCurrentPos);
    const int64_t line = Send(Message::LineFromPosition, static_cast<uint64_t>(position));
    const int64_t start = Send(Message::PositionFromLine, static_cast<uint64_t>(line));
    const auto count = [this](int64_t from, int64_t to) {
        return static_cast<size_t>(Send(Message::CountCharacters, static_cast<uint64_t>(from), to));
    };
    return {.line = static_cast<size_t>(line) + 1,
            .column = count(start, position) + 1,
            .selectedCharacters = count(Send(Message::GetSelectionStart), Send(Message::GetSelectionEnd))};
}

ViewPlace EditorView::Place() const
{
    const int64_t firstLine = Send(Message::GetFirstVisibleLine);
    return {.caret = static_cast<size_t>(Send(Message::GetCurrentPos)),
            .anchor = static_cast<size_t>(Send(Message::GetAnchor)),
            .firstLine =
                static_cast<size_t>(Send(Message::DocLineFromVisible, static_cast<uint64_t>(firstLine)))};
}

void EditorView::Place(const ViewPlace& place) const
{
    Send(Message::SetSel, std::min(place.anchor, Size()),
         static_cast<int64_t>(std::min(place.caret, Size())));
    Send(Message::SetFirstVisibleLine,
         static_cast<uint64_t>(Send(Message::VisibleFromDocLine, std::min(place.firstLine, LineCount()))));
}

size_t EditorView::LineCount() const
{
    return static_cast<size_t>(Send(Message::GetLineCount));
}

bool EditorView::IsWrappingLeftOut() const noexcept
{
    return m_view.wraps && m_isLarge;
}

void EditorView::GoToLine(size_t line) const
{
    Send(Message::EnsureVisibleEnforcePolicy, line - 1);
    Send(Message::GotoLine, line - 1);
}

size_t EditorView::StartOfLine(size_t line) const
{
    return static_cast<size_t>(Send(Message::PositionFromLine, line));
}

TextRange EditorView::Selection() const
{
    const auto start = static_cast<size_t>(Send(Message::GetSelectionStart));
    return {start, static_cast<size_t>(Send(Message::GetSelectionEnd)) - start};
}

void EditorView::Select(TextRange range) const
{
    const auto line = static_cast<uint64_t>(Send(Message::LineFromPosition, range.start));
    Send(Message::EnsureVisible, line);
    const int64_t distance = Send(Message::VisibleFromDocLine, line) - Send(Message::GetFirstVisibleLine);
    const bool isVisible = distance >= 0 && distance < Send(Message::LinesOnScreen);
    Send(Message::SetSel, range.start, static_cast<int64_t>(range.End()));
    if (!isVisible)
    {
        // At the edge, the lines around it would be missing.
        Send(Message::VerticalCentreCaret);
    }
}

void EditorView::Replace(const std::vector<Replacement>& replacements) const
{
    Send(Message::BeginUndoAction);
    const auto end = wil::scope_exit([this] { m_control.SendMessage(Message::EndUndoAction, 0, 0); });
    // From the back, so that the other ranges stay where they are.
    for (const auto& [range, text] : replacements | std::views::reverse)
    {
        Send(Message::SetTargetRange, range.start, static_cast<int64_t>(range.End()));
        Send(Message::ReplaceTarget, text.size(), reinterpret_cast<int64_t>(text.data()));
    }
}

std::vector<EditorView::ColoredPart> EditorView::ColoredParts() const
{
    const size_t size = Size();
    if (IsLog())
    {
        ColorLog(size);
    }
    else
    {
        Send(Message::Colourise, 0, -1);
    }
    // Every byte of the text and its style, and two zeros at the end.
    std::string cells(2 * size + 2, '\0');
    // As Scintilla defines it.
    struct
    {
        int64_t start;
        int64_t end;
        char* cells;
    } request{0, static_cast<int64_t>(size), cells.data()};
    Send(Message::GetStyledTextFull, 0, reinterpret_cast<int64_t>(&request));

    const auto colorOf = [this](int style) {
        const auto role = m_language ? m_language->styles.find(style) : decltype(m_language->styles.end()){};
        if (!m_language || role == m_language->styles.end())
        {
            return m_colors.text;
        }
        const auto color = m_colors.syntax.find(role->second);
        return color == m_colors.syntax.end() ? m_colors.text : color->second;
    };
    std::vector<ColoredPart> parts;
    for (size_t position = 0; position < size; ++position)
    {
        const bool isInsideOfCharacter = (static_cast<unsigned char>(cells[2 * position]) & 0xC0) == 0x80;
        const slipway::ColorValue color = isInsideOfCharacter
                                              ? parts.back().color
                                              : colorOf(static_cast<unsigned char>(cells[2 * position + 1]));
        if (parts.empty() || parts.back().color != color)
        {
            parts.push_back({{position, 0}, color});
        }
        ++parts.back().range.length;
    }
    return parts;
}

void EditorView::ShowMatches(std::shared_ptr<const std::vector<TextRange>> matches)
{
    m_matches = std::move(matches);
    Send(Message::SetIndicatorCurrent, MatchIndicator);
    Send(Message::IndicatorClearRange, 0, static_cast<int64_t>(Size()));
    MarkVisibleMatches();
}

TextRange EditorView::VisibleRange() const
{
    const int64_t firstLine = Send(Message::GetFirstVisibleLine);
    const auto lineAt = [this](int64_t visibleLine) {
        return static_cast<uint64_t>(Send(Message::DocLineFromVisible, static_cast<uint64_t>(visibleLine)));
    };
    const auto start = static_cast<size_t>(Send(Message::PositionFromLine, lineAt(firstLine)));
    const auto end = static_cast<size_t>(
        Send(Message::GetLineEndPosition, lineAt(firstLine + Send(Message::LinesOnScreen))));
    return {start, end - start};
}

winrt::Windows::Foundation::Rect EditorView::EndOfLine(size_t position) const
{
    const auto line = static_cast<uint64_t>(Send(Message::LineFromPosition, position));
    const int64_t end = Send(Message::GetLineEndPosition, line);
    // Scintilla counts the pixels of the screen.
    const auto toElement = [scale = m_control.XamlRoot().RasterizationScale()](int64_t pixels) {
        return static_cast<float>(static_cast<double>(pixels) / scale);
    };
    return {toElement(Send(Message::PointXFromPosition, 0, end)),
            toElement(Send(Message::PointYFromPosition, 0, end)), 0,
            toElement(Send(Message::TextHeight, line))};
}

void EditorView::MarkVisibleMatches() const
{
    if (!m_matches)
    {
        return;
    }
    const TextRange visible = VisibleRange();
    Send(Message::SetIndicatorCurrent, MatchIndicator);
    for (auto match = std::ranges::lower_bound(*m_matches, visible.start, {}, &TextRange::End);
         match != m_matches->end() && match->start < visible.End(); ++match)
    {
        // Marking it again would make the control paint again, without end.
        if (match->End() <= Size() &&
            Send(Message::IndicatorValueAt, MatchIndicator, static_cast<int64_t>(match->start)) == 0)
        {
            Send(Message::IndicatorFillRange, match->start, static_cast<int64_t>(match->length));
        }
    }
}

std::vector<double> EditorView::PlacesOf(const std::vector<TextRange>& ranges, size_t most) const
{
    std::vector<double> places;
    const size_t lines = LineCount();
    const size_t steps = std::min(most, lines);
    for (size_t step = 0; step < steps; ++step)
    {
        const auto positionOf = [&](size_t part) {
            return part == steps ? Size() + 1
                                 : static_cast<size_t>(Send(Message::PositionFromLine, part * lines / steps));
        };
        const auto next = std::ranges::lower_bound(ranges, positionOf(step), {}, &TextRange::start);
        if (next != ranges.end() && next->start < positionOf(step + 1))
        {
            places.push_back(static_cast<double>(step) / static_cast<double>(steps));
        }
    }
    return places;
}

void EditorView::Scope(std::optional<TextRange> range) const
{
    Send(Message::SetIndicatorCurrent, ScopeIndicator);
    Send(Message::IndicatorClearRange, 0, static_cast<int64_t>(Size()));
    if (range)
    {
        Send(Message::IndicatorFillRange, range->start, static_cast<int64_t>(range->length));
    }
}

std::optional<TextRange> EditorView::Scope() const
{
    size_t start = 0;
    if (Send(Message::IndicatorValueAt, ScopeIndicator, 0) == 0)
    {
        start = static_cast<size_t>(Send(Message::IndicatorEnd, ScopeIndicator, 0));
        if (start == 0 || start >= Size())
        {
            return std::nullopt;
        }
    }
    return TextRange{
        start, static_cast<size_t>(Send(Message::IndicatorEnd, ScopeIndicator, static_cast<int64_t>(start))) -
                   start};
}

void EditorView::Annotate(std::vector<LineNote> notes, const std::vector<TextRange>& parts)
{
    m_notes = std::move(notes);
    Send(Message::SetMarginTypeN, LineNumberMargin, TextMarginType);
    Send(Message::MarkerDeleteAll, static_cast<uint64_t>(-1));
    Send(Message::MarginTextClearAll);
    for (size_t line = 0; line < m_notes.size(); ++line)
    {
        const LineNote& note = m_notes[line];
        Send(Message::MarginSetText, line, reinterpret_cast<int64_t>(note.margin.c_str()));
        Send(Message::MarginSetStyle, line, LineNumberStyle);
        if (note.tint != LineTint::None)
        {
            Send(Message::MarkerAdd, line, static_cast<int64_t>(note.tint));
        }
    }
    Send(Message::SetIndicatorCurrent, PartIndicator);
    for (const TextRange& part : parts)
    {
        Send(Message::IndicatorFillRange, part.start, static_cast<int64_t>(part.length));
    }
    ShowNotes();
    UpdateLineNumbers();
}

void EditorView::ShowNotes() const
{
    if (m_notes.empty() || m_colors.syntax.empty())
    {
        return;
    }
    const std::pair<LineTint, slipway::ColorValue> tints[]{
        {LineTint::Added, m_colors.syntax.at(SyntaxRole::String)},
        {LineTint::Removed, m_colors.error},
        {LineTint::Changed, m_colors.syntax.at(SyntaxRole::Warning)},
        {LineTint::Missing, m_colors.lineNumbers},
    };
    for (const auto& [tint, color] : tints)
    {
        const auto marker = static_cast<uint64_t>(tint);
        Send(Message::MarkerDefine, marker, static_cast<int64_t>(MarkerSymbol::Background));
        Send(Message::MarkerSetBack, marker, ToColor(color));
        Send(Message::MarkerSetAlpha, marker, TintOpacity);
    }
    Send(Message::IndicSetFore, PartIndicator, ToColor(m_colors.syntax.at(SyntaxRole::Warning)));
}

std::pair<int64_t, int64_t> EditorView::Scrolled() const
{
    return {Send(Message::GetFirstVisibleLine), Send(Message::GetXOffset)};
}

void EditorView::ScrollTo(std::pair<int64_t, int64_t> place) const
{
    const auto now = Scrolled();
    if (now.first != place.first)
    {
        Send(Message::SetFirstVisibleLine, static_cast<uint64_t>(place.first));
    }
    if (now.second != place.second)
    {
        Send(Message::SetXOffset, static_cast<uint64_t>(place.second));
    }
}

void EditorView::FoldAll(bool isFolded) const
{
    Send(Message::FoldAll,
         Combine(isFolded ? FoldAction::Contract : FoldAction::Expand, FoldAction::ContractEveryLevel));
}

void EditorView::Focus() const
{
    m_control.Focus(FocusState::Programmatic);
}

} // namespace tystie
