#pragma once

#include "Markdown/MarkdownDocument.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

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
    };

    PreviewViewModel(DocumentsViewModel& documents, UserSettings& settings, slipway::ErrorReporter& errors);
    PreviewViewModel(const PreviewViewModel&) = delete;
    PreviewViewModel& operator=(const PreviewViewModel&) = delete;

    // changed runs when there is another result.
    void Connect(std::function<void()> changed);
    void Disconnect();

    // Whether the active document is one that has a preview.
    [[nodiscard]] bool IsAvailable() const;
    // It is available, and the user wants to see it.
    [[nodiscard]] bool IsVisible() const;
    void Toggle();

    // Reads the text again if it is another one.
    void Check();
    // Null until the first document was read.
    [[nodiscard]] const std::shared_ptr<const Preview>& Result() const noexcept;

private:
    winrt::fire_and_forget ReadInBackground();

    // What a preview was made of.
    struct State
    {
        const EditorView* editor{};
        uint64_t version{};
        std::wstring path;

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
