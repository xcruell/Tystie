#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <md4c.h>

#include "Markdown/HtmlPieces.h"
#include "Markdown/MarkdownDocument.h"

namespace tystie
{

// Turns what md4c reports into a tree, also the HTML in between.
class MarkdownTree
{
public:
    // source has to live as long as the tree is built.
    explicit MarkdownTree(std::string_view source);
    MarkdownTree(const MarkdownTree&) = delete;
    MarkdownTree& operator=(const MarkdownTree&) = delete;

    [[nodiscard]] std::vector<MarkdownBlock> Take();

    void Enter(MD_BLOCKTYPE type, const void* detail);
    void Leave(MD_BLOCKTYPE type);
    void Enter(MD_SPANTYPE type, const void* detail);
    void Leave(MD_SPANTYPE type);
    void Add(MD_TEXTTYPE type, std::string_view text);

private:
    // A block that is not finished.
    struct Level
    {
        MarkdownBlock* block{};
        // What was open in HTML before.
        size_t containers{};
    };
    // Something like a <div>. It may contain Markdown.
    struct HtmlContainer
    {
        std::string name;
        std::optional<MarkdownBlock::Side> side;
    };
    // Something like a <b> or an <a>.
    struct HtmlFormat
    {
        std::string name;
        std::wstring link;
    };

    [[nodiscard]] bool HasFormat(std::string_view first, std::string_view second) const;
    [[nodiscard]] MarkdownSpan Format(MarkdownSpan::Kind kind) const;
    void Open(MarkdownBlock block);
    // The block for the next text.
    [[nodiscard]] MarkdownBlock& TextBlock();
    void CloseLooseText();
    void AddText(MarkdownBlock& block, MarkdownSpan::Kind kind, std::wstring text) const;
    // True if the text so far only says that the quote is a notice.
    [[nodiscard]] bool TakeNotice();
    // GitHub only ticks off items. Headings that begin in the same way are common in plans, though.
    void TakeTask();
    void RememberPosition(std::string_view text);

    // HTML arrives in parts, but a tag is only complete at the end.
    void FinishHtml();
    void StartTag(const HtmlPiece& tag);
    void EndTag(const HtmlPiece& tag);
    void StartContainer(const HtmlPiece& tag);
    void EndContainer(const std::string& name);
    void AddHtmlText(std::string_view text);
    void AddHtmlPicture(const HtmlPiece& tag);
    // From 1 to 6. 0 outside of a heading.
    [[nodiscard]] unsigned HtmlHeading() const;

    std::string_view m_source;
    MarkdownBlock m_root;
    // From the outermost to the innermost.
    std::vector<Level> m_open;
    size_t m_skippedLevels{};
    // In the current outermost block.
    size_t m_tasks{};
    bool m_hasLooseText{};
    int m_bold{};
    int m_italic{};
    int m_struckOut{};
    int m_pictures{};
    bool m_isCode{};
    std::wstring m_link;
    std::string m_html;
    // Where m_html begins in the document.
    std::string_view m_htmlStart;
    bool m_isHtmlBlock{};
    bool m_needsBullet{};
    std::vector<HtmlContainer> m_containers;
    std::vector<HtmlFormat> m_formats;
};

} // namespace tystie
