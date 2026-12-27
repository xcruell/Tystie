#pragma once

#include "Documents/TextFormat.h"
#include "Editor/SyntaxPalette.h"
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
    void Show(const SyntaxPalette& colors) const;

    // Counts as saved and cannot be undone. The caret stays in its line if there is one.
    void Text(std::string_view text) const;
    [[nodiscard]] std::string Text() const;
    [[nodiscard]] bool IsEmpty() const;
    [[nodiscard]] bool IsModified() const;
    void MarkSaved() const;
    // Counts every change of the text.
    [[nodiscard]] uint64_t Version() const noexcept;

    // Whether the user can change the text.
    void Lock(bool isLocked) const;
    // For new lines.
    void NewLines(LineEnding ending) const;
    // Changes all lines. Can be undone in one step.
    void ConvertLineEndings(LineEnding ending) const;

    [[nodiscard]] bool CanExecute(EditCommand command) const;
    void Execute(EditCommand command) const;

    [[nodiscard]] CaretPlace Caret() const;
    [[nodiscard]] size_t LineCount() const;
    // Lines start with 1. Behind the end, the last one is meant.
    void GoToLine(size_t line) const;
    void Focus() const;

private:
    using Message = winrt::WinUIEditor::ScintillaMessage;

    // The result of a message, after checking whether it has worked.
    int64_t Send(Message message, uint64_t first = 0, int64_t second = 0) const;
    void SetUp(winrt::Microsoft::UI::Xaml::XamlRoot const& root);
    void AddHandlers();
    void UpdateLineNumbers() const;

    slipway::ErrorReporter& m_errors;
    winrt::WinUIEditor::EditorBaseControl m_control;
    // Empty while nothing is connected.
    std::shared_ptr<Events> m_events{std::make_shared<Events>()};
    std::shared_ptr<uint64_t> m_version{std::make_shared<uint64_t>()};
};

} // namespace tystie
