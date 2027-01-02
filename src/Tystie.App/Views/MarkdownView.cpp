#include "pch.h"
#include "Views/MarkdownView.h"

#include "Language/Texts.h"
#include "Languages/Words.h"
#include "Markdown/LinkTarget.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using slipway::ThemeResource;
using ElementStyle = winrt::Microsoft::UI::Xaml::Style;

namespace
{

constexpr const wchar_t* ErrorContext = L"Preview";

// errors lives as long as the program.
winrt::fire_and_forget OpenInBrowser(winrt::Windows::Foundation::Uri address, slipway::ErrorReporter& errors)
{
    try
    {
        const bool isOpen = co_await winrt::Windows::System::Launcher::LaunchUriAsync(address);
        THROW_HR_IF(HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION), !isOpen);
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

} // namespace

MarkdownView::MarkdownView(PreviewViewModel& preview, PreviewPictures& pictures,
                           DocumentsViewModel& documents, XamlRoot const& root,
                           std::function<void(std::wstring path)> openFile,
                           slipway::WheelScrolling& scrolling, slipway::IconProvider& icons,
                           slipway::ErrorReporter& errors)
    : m_preview{preview}, m_pictures{pictures}, m_documents{documents}, m_openFile{std::move(openFile)},
      m_errors{errors}, m_elements{root,
                                   documents.Languages(),
                                   {.followLink = [this](const std::wstring& link) { FollowLink(link); },
                                    .tick = [this](FrameworkElement const& mark,
                                                   size_t taskNumber) { return Tick(mark, taskNumber); }},
                                   pictures,
                                   icons,
                                   errors},
      m_filling{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread().CreateTimer()}
{
    m_filling.Interval(std::chrono::milliseconds{1});
    m_filling.IsRepeating(false);
    m_fillingRevoker = m_filling.Tick(
        winrt::auto_revoke, [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [this] { Fill(); }); });
    m_pane.Style(ThemeResource<ElementStyle>(L"MarkdownPaneStyle"));
    m_blocks.Style(ThemeResource<ElementStyle>(L"MarkdownPageStyle"));
    m_scroller.Content(m_blocks);
    Automation::AutomationProperties::SetName(m_scroller, CurrentTexts().preview());
    scrolling.Enable(m_scroller);
    // Pictures are loaded later, and in another width the lines break elsewhere.
    m_sizeRevoker = m_blocks.SizeChanged(winrt::auto_revoke, [this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [this] {
            m_followed.reset();
            Follow();
        });
    });
    m_pane.Child(m_scroller);
}

MarkdownView::~MarkdownView()
{
    m_filling.Stop();
}

FrameworkElement MarkdownView::Element() const
{
    return m_pane;
}

void MarkdownView::Paint(const SyntaxPalette& colors)
{
    m_pane.Background(CreateBrush(colors.background));
    m_elements.Paint(colors);
    m_shown.reset();
    Update();
}

void MarkdownView::Update()
{
    const std::shared_ptr<const PreviewViewModel::Preview> preview = m_preview.Result();
    if (!preview || preview == m_shown)
    {
        return;
    }
    const UIElementCollection elements = m_blocks.Children();
    if (preview->isTooLarge)
    {
        elements.Clear();
        elements.Append(slipway::CreateText(CurrentTexts().previewTooLarge(), L"FindProblemStyle"));
        m_shown = nullptr;
        m_firstMissing = m_missingEnd = 0;
        return;
    }
    const std::vector<MarkdownBlock>& blocks = preview->blocks;
    size_t same = 0;
    size_t sameAtEnd = 0;
    if (m_shown && m_shown->documentPath == preview->documentPath && m_shown->pictures == preview->pictures &&
        m_shown->choices == preview->choices)
    {
        const auto old = [this](size_t element) -> const MarkdownBlock& {
            return m_shown
                ->blocks[element < m_firstMissing ? element : element + m_missingEnd - m_firstMissing];
        };
        const size_t oldSize = elements.Size();
        const size_t most = std::min(oldSize, blocks.size());
        while (same < most && old(same) == blocks[same])
        {
            ++same;
        }
        while (sameAtEnd < most - same &&
               old(oldSize - 1 - sameAtEnd) == blocks[blocks.size() - 1 - sameAtEnd])
        {
            ++sameAtEnd;
        }
    }
    if (same == elements.Size() && same == blocks.size())
    {
        // Nothing moves, such as after a task was ticked.
        m_shown = preview;
        m_firstMissing = m_missingEnd = same;
        Follow();
        return;
    }
    while (elements.Size() > same + sameAtEnd)
    {
        elements.RemoveAt(elements.Size() - 1 - static_cast<uint32_t>(sameAtEnd));
    }
    if (preview->isWhileTyping)
    {
        m_pictures.Hesitate();
    }
    if (!m_followsText && (!m_shown || m_shown->documentPath != preview->documentPath))
    {
        ScrollTo(0);
    }
    m_shown = preview;
    m_firstMissing = same;
    m_missingEnd = blocks.size() - sameAtEnd;
    Fill();
    m_followed.reset();
    m_scroller.UpdateLayout();
    Follow();
}

void MarkdownView::Fill()
{
    constexpr std::chrono::milliseconds Moment{12};
    const auto end = std::chrono::steady_clock::now() + Moment;
    while (m_firstMissing < m_missingEnd && std::chrono::steady_clock::now() < end)
    {
        m_blocks.Children().InsertAt(static_cast<uint32_t>(m_firstMissing),
                                     m_elements.Create(m_shown->blocks[m_firstMissing], *m_shown));
        ++m_firstMissing;
    }
    if (m_firstMissing < m_missingEnd)
    {
        m_filling.Start();
    }
}

double MarkdownView::OffsetOf(size_t block) const
{
    const size_t element =
        block < m_firstMissing ? block : std::max(block, m_missingEnd) - (m_missingEnd - m_firstMissing);
    return element < m_blocks.Children().Size()
               ? m_blocks.Children().GetAt(static_cast<uint32_t>(element)).ActualOffset().y
               : m_blocks.ActualHeight();
}

void MarkdownView::Follow()
{
    const EditorView& editor = *m_documents.Active().editor;
    const size_t position = editor.VisibleRange().start;
    if (!m_shown || !m_followsText || m_followed == position)
    {
        return;
    }
    m_followed = position;
    if (position == 0)
    {
        ScrollTo(0);
        return;
    }
    if (editor.IsAtEnd())
    {
        ScrollTo(m_scroller.ScrollableHeight());
        return;
    }
    // Between the beginnings of two blocks, both sides move evenly.
    const std::vector<MarkdownBlock>& blocks = m_shown->blocks;
    std::optional<size_t> before;
    size_t behind = 0;
    for (; behind < blocks.size() && blocks[behind].position.value_or(0) <= position; ++behind)
    {
        if (blocks[behind].position)
        {
            before = behind;
        }
    }
    const size_t start = before ? *blocks[*before].position : 0;
    const size_t end = behind < blocks.size() ? *blocks[behind].position : editor.Size();
    const double top = before ? OffsetOf(*before) : 0;
    const double share =
        end > start ? static_cast<double>(position - start) / static_cast<double>(end - start) : 0;
    ScrollTo(top + std::min(share, 1.0) * (OffsetOf(behind) - top));
}

void MarkdownView::FollowsText(bool followsText)
{
    m_followsText = followsText;
    m_followed.reset();
    Follow();
}

void MarkdownView::Focus() const
{
    // Then the keys scroll.
    static_cast<void>(m_scroller.Focus(FocusState::Programmatic));
}

void MarkdownView::ScrollTo(double offset) const
{
    m_scroller.ScrollTo(
        m_scroller.HorizontalOffset(), offset,
        ScrollingScrollOptions{ScrollingAnimationMode::Disabled, ScrollingSnapPointsMode::Ignore});
}

void MarkdownView::FollowLink(const std::wstring& link)
{
    const LinkTarget target = ReadLink(link, m_shown ? m_shown->documentPath : std::wstring{});
    switch (target.kind)
    {
    case LinkTarget::Kind::Web:
        OpenInBrowser(winrt::Windows::Foundation::Uri{target.value}, m_errors);
        break;
    case LinkTarget::Kind::Heading:
        ScrollToHeading(ToLower(target.value));
        break;
    case LinkTarget::Kind::File:
        m_openFile(target.value);
        break;
    case LinkTarget::Kind::Other:
        break;
    }
}

bool MarkdownView::Tick(FrameworkElement const& mark, size_t taskNumber)
{
    DependencyObject outermost = mark;
    for (auto parent = Media::VisualTreeHelper::GetParent(outermost); parent && parent != m_blocks;
         parent = Media::VisualTreeHelper::GetParent(outermost))
    {
        outermost = parent;
    }
    uint32_t element = 0;
    if (!m_blocks.Children().IndexOf(outermost.as<UIElement>(), element) || m_shown != m_preview.Result())
    {
        return false;
    }
    const size_t block = element < m_firstMissing ? element : element + m_missingEnd - m_firstMissing;
    if (!m_preview.Tick(block, taskNumber))
    {
        return false;
    }
    // The element shows it already.
    m_shown = m_preview.Result();
    return true;
}

void MarkdownView::ScrollToHeading(std::wstring_view anchor) const
{
    if (!m_shown)
    {
        return;
    }
    std::map<std::wstring, size_t> used;
    for (size_t index = 0; index < m_shown->blocks.size(); ++index)
    {
        const MarkdownBlock& block = m_shown->blocks[index];
        if (block.kind != MarkdownBlock::Kind::Heading)
        {
            continue;
        }
        std::wstring name = AnchorOf(block);
        if (const size_t count = used[name]++; count > 0)
        {
            name += L"-" + std::to_wstring(count);
        }
        if (name == anchor)
        {
            ScrollTo(OffsetOf(index));
            return;
        }
    }
}

} // namespace tystie
