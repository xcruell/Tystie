#pragma once

#include "Editor/EditorView.h"
#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PreviewPictures.h"
#include "ViewModels/PreviewViewModel.h"

namespace tystie
{

// Creates the elements that show Markdown.
class MarkdownElements
{
public:
    using Element = winrt::Microsoft::UI::Xaml::FrameworkElement;

    struct Actions
    {
        // Gets a link as the document says it.
        std::function<void(std::wstring link)> followLink;
        // Ticks a task off, or takes that back. mark is the element of it. False if that does not work now.
        std::function<bool(Element const& mark, size_t taskNumber)> tick;
    };

    MarkdownElements(winrt::Microsoft::UI::Xaml::XamlRoot const& root, const LanguageCatalog& languages,
                     Actions actions, PreviewPictures& pictures, slipway::IconProvider& icons,
                     slipway::ErrorReporter& errors);

    // Elements that exist already keep their colors.
    void Paint(const SyntaxPalette& colors);
    [[nodiscard]] Element Create(const MarkdownBlock& block, const PreviewViewModel::Preview& preview) const;

private:
    using Panel = winrt::Microsoft::UI::Xaml::Controls::StackPanel;
    using Inlines = winrt::Microsoft::UI::Xaml::Documents::InlineCollection;

    [[nodiscard]] Panel CreateAll(const std::vector<MarkdownBlock>& blocks,
                                  const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::RichTextBlock CreateText(
        const MarkdownBlock& block, const wchar_t* style, const PreviewViewModel::Preview& preview) const;
    // Adds the spans from first on that belong to the same link, and returns the next one.
    size_t AddSpans(Inlines const& inlines, const std::vector<MarkdownSpan>& spans, size_t first,
                    const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateList(const MarkdownBlock& list,
                                     const PreviewViewModel::Preview& preview) const;
    // What stands in front of the item.
    [[nodiscard]] Element CreateMarker(const MarkdownBlock& list, size_t index,
                                       const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateHeading(const MarkdownBlock& heading,
                                        const PreviewViewModel::Preview& preview) const;
    // For an item or a heading.
    [[nodiscard]] Element CreateTaskMark(const MarkdownBlock& task, const wchar_t* style,
                                         const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateQuote(const MarkdownBlock& quote,
                                      const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateTable(const MarkdownBlock& table,
                                      const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateCode(const MarkdownBlock& code,
                                     const PreviewViewModel::Preview& preview) const;
    [[nodiscard]] Element CreateCopyButton(std::wstring text) const;
    [[nodiscard]] Element CreatePicture(const MarkdownSpan& picture,
                                        const PreviewViewModel::Preview& preview) const;
    // image leads to the link of the picture, if it has one.
    [[nodiscard]] Element AddLink(const MarkdownSpan& picture,
                                  winrt::Microsoft::UI::Xaml::Controls::Image const& image,
                                  const std::wstring& documentPath) const;
    // Instead of a picture that cannot be shown, or must not be loaded.
    [[nodiscard]] Element CreatePlaceholder(const MarkdownSpan& picture,
                                            const std::wstring& documentPath) const;

    const LanguageCatalog& m_languages;
    Actions m_actions;
    PreviewPictures& m_pictures;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    // Never visible. Colors the code.
    std::unique_ptr<EditorView> m_code;
    SyntaxPalette m_colors;
};

} // namespace tystie
