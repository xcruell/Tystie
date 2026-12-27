#include "pch.h"
#include "Editor/EditorView.h"

#include "Language/Texts.h"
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

// Numbers that Scintilla defines, see https://www.scintilla.org/ScintillaDoc.html.
constexpr uint64_t DefaultStyle = 32;
constexpr uint64_t LineNumberStyle = 33;
constexpr uint64_t LineNumberMargin = 0;
constexpr uint64_t SymbolMargin = 1;
constexpr int64_t NumberMarginType = 1;
constexpr int TextInserted = 1;
constexpr int TextDeleted = 2;
constexpr int BeforeInsertion = 0x400;
constexpr int BeforeDeletion = 0x800;
constexpr int64_t OutOfMemory = 2;
constexpr uint64_t ControlKey = 2 << 16;
// The user can scroll as wide as the longest line that was visible.
constexpr uint64_t FirstScrollWidth = 1;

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

const char* FixedWidthFont()
{
    // Comes with Windows 11, or with the terminal.
    static const bool HasCascadia = IsFontInstalled(L"Cascadia Mono");
    return HasCascadia ? "Cascadia Mono" : "Consolas";
}

} // namespace

EditorView::EditorView(XamlRoot const& root, slipway::ErrorReporter& errors) : m_errors{errors}
{
    SetUp(root);
    AddHandlers();
}

EditorView::EditorView(const EditorView& previous, XamlRoot const& root, slipway::ErrorReporter& errors)
    : m_errors{errors}, m_version{previous.m_version}
{
    SetUp(root);
    // Scintilla deletes a text together with the last view that shows it.
    Send(Message::SetDocPointer, 0, previous.Send(Message::GetDocPointer));
    Send(Message::SetSel, static_cast<uint64_t>(previous.Send(Message::GetAnchor)),
         previous.Send(Message::GetCurrentPos));
    Send(Message::SetFirstVisibleLine, static_cast<uint64_t>(previous.Send(Message::GetFirstVisibleLine)));
    AddHandlers();
}

EditorView::~EditorView()
{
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
    const int64_t result = m_control.SendMessage(message, first, second);
    // Without this, too little memory would go unnoticed, and a part of the text would be missing.
    if (const int64_t status = m_control.SendMessage(Message::GetStatus, 0, 0); status != 0)
    {
        m_control.SendMessage(Message::SetStatus, 0, 0);
        THROW_HR_MSG(status == OutOfMemory ? E_OUTOFMEMORY : E_FAIL, "Scintilla reports %lld for message %d",
                     status, static_cast<int>(message));
    }
    return result;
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
    Send(Message::SetMultipleSelection, true);
    Send(Message::SetAdditionalSelectionTyping, true);
    Send(Message::SetCaretLineVisibleAlways, true);
    Send(Message::SetMarginTypeN, LineNumberMargin, NumberMarginType);
    Send(Message::SetMarginWidthN, SymbolMargin, 0);
    Send(Message::SetMarginLeft, 0,
         static_cast<int64_t>(slipway::ThemeResource<double>(L"EditorTextMargin")));
    // Would cut off the background of the current line.
    Send(Message::SetMarginRight, 0, 0);
}

void EditorView::AddHandlers()
{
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
    editor.UpdateUI(guarded([](const Events& events, auto const&) {
        if (events.caretMoved)
        {
            events.caretMoved();
        }
    }));
    editor.Modified([version = m_version](auto&&, ModifiedEventArgs const& args) {
        if ((args.ModificationType() & (TextInserted | TextDeleted)) != 0)
        {
            ++*version;
        }
    });
    editor.ZoomChanged(guarded([this](const Events&, auto const&) { UpdateLineNumbers(); }));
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

void EditorView::Show(const SyntaxPalette& colors) const
{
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
    paint(Part::CaretLineBack, colors.currentLine);
    paint(Part::Caret, colors.caret);
    paint(Part::CaretAdditional, colors.caret);
    UpdateLineNumbers();
}

void EditorView::UpdateLineNumbers() const
{
    // One digit more than needed, so that the text rarely moves while typing.
    const std::string widest(std::max<size_t>(std::to_string(LineCount()).size() + 1, 4), '9');
    const int64_t width =
        Send(Message::TextWidth, LineNumberStyle, reinterpret_cast<int64_t>(widest.c_str()));
    Send(Message::SetMarginWidthN, LineNumberMargin, width);
}

void EditorView::Text(std::string_view text) const
{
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

std::string EditorView::Text() const
{
    const auto length = static_cast<size_t>(Send(Message::GetLength));
    const auto text = reinterpret_cast<const char*>(Send(Message::GetCharacterPointer));
    return {text, length};
}

bool EditorView::IsEmpty() const
{
    return Send(Message::GetLength) == 0;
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
    case EditCommand::Copy:
    case EditCommand::Delete:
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

size_t EditorView::LineCount() const
{
    return static_cast<size_t>(Send(Message::GetLineCount));
}

void EditorView::GoToLine(size_t line) const
{
    Send(Message::EnsureVisibleEnforcePolicy, line - 1);
    Send(Message::GotoLine, line - 1);
}

void EditorView::Focus() const
{
    m_control.Focus(FocusState::Programmatic);
}

} // namespace tystie
