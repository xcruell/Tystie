#pragma once

#include "Markdown/MarkdownDocument.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

enum class PreviewPlace
{
    // Only the text.
    Hidden,
    Beside,
    // Only the preview.
    Alone,
};

// The active document as Markdown, read in the background while the user types. Use it only on the UI thread.
class PreviewViewModel
{
public:
    struct Preview
    {
        std::vector<MarkdownBlock> blocks;
        // The files of the pictures that can be shown, by what the document says.
        std::map<std::wstring, std::wstring> pictures;
        // Links are relative to it. Empty for a text that is not saved.
        std::wstring documentPath;
        bool isTooLarge{};
        // The user allows it.
        bool loadsPictures{};
        // The document is changing.
        bool isWhileTyping{};
    };

    PreviewViewModel(DocumentsViewModel& documents, UserSettings& settings, slipway::ErrorReporter& errors);
    PreviewViewModel(const PreviewViewModel&) = delete;
    PreviewViewModel& operator=(const PreviewViewModel&) = delete;

    // changed runs when there is another result.
    void Connect(std::function<void()> changed);
    void Disconnect();

    // Whether the active document is one that has a preview.
    [[nodiscard]] bool IsAvailable() const;
    // Hidden if the active document has none.
    [[nodiscard]] PreviewPlace Place() const;
    void Show(PreviewPlace place);
    // Shows it where it was last, or hides it.
    void Toggle();

    // Reads the text again if it is another one.
    void Check();
    // Null until the first document was read.
    [[nodiscard]] const std::shared_ptr<const Preview>& Result() const noexcept;

private:
    winrt::fire_and_forget ReadInBackground(bool isWhileTyping);

    // What a preview was made of.
    struct State
    {
        const EditorView* editor{};
        uint64_t version{};
        std::wstring path;
        bool loadsPictures{};

        [[nodiscard]] bool operator==(const State&) const = default;
    };

    DocumentsViewModel& m_documents;
    UserSettings& m_settings;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_timer;
    std::function<void()> m_changed;
    // The newest one that is read or will be read.
    State m_requested;
    std::shared_ptr<const Preview> m_result;
};

} // namespace tystie
