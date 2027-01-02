#pragma once

#include "Documents/TextFormat.h"
#include "Composition/UserSettings.h"
#include "Editor/SyntaxPalette.h"
#include "Languages/LanguageCatalog.h"
#include "Search/SearchEngine.h"
#include "Session/SessionStore.h"
#include "Slipway/Composition/ErrorReporter.h"

namespace tystie
{

enum class EditCommand
{
    Undo,
    Redo,
    Cut,
    Copy,
    Paste,
    Delete,
    SelectAll,
};

struct CaretPlace
{
    // Both start with 1. A column is a character, and not a byte.
    size_t line{1};
    size_t column{1};
    size_t selectedCharacters{};
};

enum class LineTint
{
    None,
    Added,
    Removed,
    Changed,
    // There is no line, only space beside one.
    Missing,
};

// What stands beside a line instead of its number, and the color behind it.
struct LineNote
{
    std::string margin;
    LineTint tint{};
};

// The text of one document, with its history for undoing. The only class that knows Scintilla, and that its
// positions count bytes of UTF-8. Use it only on the UI thread.
class EditorView
{
public:
    struct Events
    {
        // The text is not the saved one any more, or is it again.
        std::function<void()> modifiedChanged;
        std::function<void()> caretMoved;
        // Also by a program, and before the change is visible.
        std::function<void()> scrolled;
        // With the mouse wheel. See ViewSettings.
        std::function<void(int zoom)> zoomed;
        // For its own menu, relative to the element.
        std::function<void(winrt::Windows::Foundation::Point)> menuRequested;
    };

    // root belongs to the window that will show it.
    EditorView(winrt::Microsoft::UI::Xaml::XamlRoot const& root, slipway::ErrorReporter& errors);
    // Shows the same text with the same history, for a new window. previous has to be deleted afterwards.
    EditorView(const EditorView& previous, winrt::Microsoft::UI::Xaml::XamlRoot const& root,
               slipway::ErrorReporter& errors);
    ~EditorView();
    EditorView& operator=(const EditorView&) = delete;

    void Connect(Events events);
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Control Element() const;
    void Show(const SyntaxPalette& colors);
    void Show(const ViewSettings& view);
    // Null for plain text. language has to outlive this object.
    void Language(const LanguageDefinition* language);

    // Counts as saved and cannot be undone. The caret stays in its line if there is one.
    void Text(std::string_view text);
    // Adds to a text that is not edited, even if it is locked. Counts as saved and cannot be undone. The end
    // stays visible if it was.
    void Append(std::string_view text);
    [[nodiscard]] std::string Text() const;
    [[nodiscard]] std::string Text(TextRange range) const;
    // Enough to recognize the language.
    [[nodiscard]] std::string FirstCharacters() const;
    [[nodiscard]] bool IsEmpty() const;
    // In bytes.
    [[nodiscard]] size_t Size() const;
    [[nodiscard]] bool IsModified() const;
    void MarkSaved() const;
    // Counts every change of the text.
    [[nodiscard]] uint64_t Version() const noexcept;

    // Whether the user can change the text.
    void Lock(bool isLocked) const;
    [[nodiscard]] bool IsLocked() const;
    // For new lines.
    void NewLines(LineEnding ending) const;
    // Changes all lines. Can be undone in one step.
    void ConvertLineEndings(LineEnding ending) const;

    [[nodiscard]] bool CanExecute(EditCommand command) const;
    void Execute(EditCommand command) const;

    [[nodiscard]] CaretPlace Caret() const;
    [[nodiscard]] ViewPlace Place() const;
    // Places behind the end are moved there.
    void Place(const ViewPlace& place) const;
    [[nodiscard]] size_t LineCount() const;
    // Whether the last line is visible.
    [[nodiscard]] bool IsAtEnd() const;
    void ScrollToEnd() const;
    // Although it is switched on, because the text is too large.
    [[nodiscard]] bool IsWrappingLeftOut() const noexcept;
    // Lines start with 1. Behind the end, the last one is meant.
    void GoToLine(size_t line) const;

    // line starts with 0.
    [[nodiscard]] size_t StartOfLine(size_t line) const;
    // The main one, if there are several.
    [[nodiscard]] TextRange Selection() const;
    // Also makes it visible.
    void Select(TextRange range) const;
    // The ranges have to be in order. Can be undone in one step.
    void Replace(const std::vector<Replacement>& replacements) const;
    // The text that the user can see now, in whole lines.
    [[nodiscard]] TextRange VisibleRange() const;
    // Where the line with this position ends on the screen, relative to the element, and how high it is.
    [[nodiscard]] winrt::Windows::Foundation::Rect EndOfLine(size_t position) const;
    struct ColoredPart
    {
        TextRange range;
        slipway::ColorValue color;
    };
    // The whole text, divided where the color changes.
    [[nodiscard]] std::vector<ColoredPart> ColoredParts() const;
    // Highlights ranges, which have to be in order. Null: none.
    void ShowMatches(std::shared_ptr<const std::vector<TextRange>> matches);
    // Where these ranges are in the whole text, as shares from 0 to 1, but at most so many of them.
    [[nodiscard]] std::vector<double> PlacesOf(const std::vector<TextRange>& ranges, size_t most) const;
    // A part of the text that grows and shrinks together with it. Invisible.
    void Scope(std::optional<TextRange> range) const;
    [[nodiscard]] std::optional<TextRange> Scope() const;

    // For a text that is only shown. notes has one entry for each line. parts are highlighted within the
    // lines.
    void Annotate(std::vector<LineNote> notes, const std::vector<TextRange>& parts);
    // The first visible line, which starts with 0, and how far the text is moved to the left.
    [[nodiscard]] std::pair<int64_t, int64_t> Scrolled() const;
    void ScrollTo(std::pair<int64_t, int64_t> place) const;

    void FoldAll(bool isFolded) const;
    void Focus() const;

private:
    using Message = winrt::WinUIEditor::ScintillaMessage;

    // The result of a message, after checking whether it has worked.
    int64_t Send(Message message, uint64_t first = 0, int64_t second = 0) const;
    // The error since the last call, or 0.
    [[nodiscard]] int64_t TakeStatus() const;
    void SetUp(winrt::Microsoft::UI::Xaml::XamlRoot const& root);
    void AddHandlers();
    void KeepFilesAway();
    void ApplyView() const;
    void ShowNotes() const;
    void UpdateLineNumbers() const;
    void PaintLanguage() const;
    void MarkFolds() const;
    // Gives the lines their colors, at least up to end. The rest follows bit by bit.
    void ColorLog(size_t end) const;
    [[nodiscard]] bool IsLog() const;
    // Marks the bracket beside the caret, and the one that belongs to it.
    void MatchBraces() const;
    // Only where the user can see them, because there may be millions.
    void MarkVisibleMatches() const;

    slipway::ErrorReporter& m_errors;
    winrt::WinUIEditor::EditorBaseControl m_control;
    const LanguageDefinition* m_language{};
    ViewSettings m_view;
    bool m_isLarge{};
    SyntaxPalette m_colors;
    std::shared_ptr<const std::vector<TextRange>> m_matches;
    // Empty: the lines have their numbers.
    std::vector<LineNote> m_notes;
    // The control itself only goes on coloring while it paints.
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_coloring;
    // Empty while nothing is connected.
    std::shared_ptr<Events> m_events{std::make_shared<Events>()};
    std::shared_ptr<uint64_t> m_version{std::make_shared<uint64_t>()};
};

} // namespace tystie
