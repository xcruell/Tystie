#pragma once

#include "Slipway/Controls/WheelScrolling.h"
#include "Views/MarkdownElements.h"

namespace tystie
{

// The preview beside a Markdown text.
class MarkdownView
{
public:
    // openFile gets the path of a file that a link leads to.
    MarkdownView(PreviewViewModel& preview, PreviewPictures& pictures, DocumentsViewModel& documents,
                 winrt::Microsoft::UI::Xaml::XamlRoot const& root,
                 std::function<void(std::wstring path)> openFile, slipway::WheelScrolling& scrolling,
                 slipway::IconProvider& icons, slipway::ErrorReporter& errors);
    ~MarkdownView();
    MarkdownView(const MarkdownView&) = delete;
    MarkdownView& operator=(const MarkdownView&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Paint(const SyntaxPalette& colors);
    // Shows the newest result. Blocks that are the same keep their elements.
    void Update();
    // Scrolls to what the text shows, if that is something else than before.
    void Follow();
    // Off while the text is hidden, because it has no place on the screen then.
    void FollowsText(bool followsText);
    void Focus() const;

private:
    // Creates the missing elements for a moment, and the others later: many of them take seconds.
    void Fill();
    void FollowLink(const std::wstring& link);
    // See MarkdownElements::Actions.
    bool Tick(winrt::Microsoft::UI::Xaml::FrameworkElement const& mark, size_t taskNumber);
    void ScrollToHeading(std::wstring_view anchor) const;
    void ScrollTo(double offset) const;
    // Where the block begins, in the scrolled content. If its element is missing: where that will be.
    [[nodiscard]] double OffsetOf(size_t block) const;

    PreviewViewModel& m_preview;
    PreviewPictures& m_pictures;
    DocumentsViewModel& m_documents;
    std::function<void(std::wstring)> m_openFile;
    slipway::ErrorReporter& m_errors;
    MarkdownElements m_elements;
    winrt::Microsoft::UI::Xaml::Controls::Border m_pane;
    winrt::Microsoft::UI::Xaml::Controls::ScrollView m_scroller;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_blocks;
    // What m_blocks shows, except for the blocks from m_firstMissing to before m_missingEnd.
    std::shared_ptr<const PreviewViewModel::Preview> m_shown;
    size_t m_firstMissing{};
    size_t m_missingEnd{};
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer m_filling;
    winrt::Microsoft::UI::Dispatching::DispatcherQueueTimer::Tick_revoker m_fillingRevoker;
    winrt::Microsoft::UI::Xaml::FrameworkElement::SizeChanged_revoker m_sizeRevoker;
    std::optional<size_t> m_followed;
    bool m_followsText{true};
};

} // namespace tystie
