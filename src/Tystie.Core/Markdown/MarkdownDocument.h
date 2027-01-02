#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tystie
{

// A piece of text in one format.
struct MarkdownSpan
{
    enum class Kind
    {
        Text,
        Code,
        LineBreak,
        // text describes it.
        Picture,
    };

    Kind kind{};
    std::wstring text;
    bool isBold{};
    bool isItalic{};
    bool isStruckOut{};
    // As it is written. Empty: no link.
    std::wstring link;
    // Where a picture is, as it is written.
    std::wstring source;
    // How wide the document wants the picture, in effective pixels.
    std::optional<unsigned> width;

    [[nodiscard]] bool operator==(const MarkdownSpan&) const = default;
};

struct MarkdownBlock
{
    enum class Kind
    {
        Paragraph,
        Heading,
        Quote,
        // Contains only items.
        List,
        Item,
        Code,
        Rule,
        // Contains only rows, and those only cells.
        Table,
        Row,
        Cell,
    };

    enum class Side
    {
        Left,
        Center,
        Right,
    };

    // A quote that GitHub shows as a notice.
    enum class Notice
    {
        Note,
        Tip,
        Important,
        Warning,
        Caution,
    };

    Kind kind{};
    // For a heading, from 1 to 6.
    unsigned level{};
    // Of the first item, if the list has numbers.
    std::optional<unsigned> firstNumber;
    // Only for an item or a heading that can be ticked off.
    std::optional<bool> isDone;
    // Then: counts from 0 within the outermost block, and where the character between the brackets is, in
    // bytes.
    size_t taskNumber{};
    size_t taskMark{};
    // For a quote.
    std::optional<Notice> notice;
    // For a cell, a paragraph, a heading and a table.
    Side side{};
    bool isInHeader{};
    // The language of code, as it is written.
    std::wstring language;
    // UTF-8.
    std::string code;
    std::vector<MarkdownSpan> spans;
    std::vector<MarkdownBlock> children;
    // The first text of the block in the document, in bytes. Unknown for a block without text.
    std::optional<size_t> position;

    // Two blocks are the same although they are in different places.
    [[nodiscard]] bool operator==(const MarkdownBlock& other) const;
};

// text is UTF-8 with up to 4 GB. Common HTML is read as what it
// shows, such as pictures, headings and formats. Nothing in it ever runs, and unknown tags remain text.
[[nodiscard]] std::vector<MarkdownBlock> ParseMarkdown(std::string_view text);

// outermost is one of the blocks that ParseMarkdown returns. Null if it has no task with this number.
[[nodiscard]] MarkdownBlock* FindTask(MarkdownBlock& outermost, size_t taskNumber);

// What a link like #my-heading calls a heading, in the way that GitHub does. The same one again gets a
// number, which is up to the caller.
[[nodiscard]] std::wstring AnchorOf(const MarkdownBlock& heading);

} // namespace tystie
