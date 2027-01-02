#include <CppUnitTest.h>

#include <Windows.h>

#include "Markdown/LinkTarget.h"
#include "Markdown/MarkdownDocument.h"
#include "Markdown/PictureContent.h"
#include "Markdown/SvgDrawing.h"
#include "Markdown/TextOutline.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace tystie::tests
{

namespace
{

using Block = MarkdownBlock::Kind;
using Span = MarkdownSpan::Kind;
using Target = LinkTarget::Kind;

MarkdownBlock First(std::string_view text)
{
    return ParseMarkdown(text).at(0);
}

size_t DepthOf(const MarkdownBlock& block)
{
    size_t depth = 0;
    for (const MarkdownBlock& child : block.children)
    {
        depth = std::max(depth, DepthOf(child));
    }
    return depth + 1;
}

} // namespace

TEST_CLASS(MarkdownTests)
{
public:
    TEST_METHOD(ReadsBlocks)
    {
        const std::string text = "# Title\n\nSome\ntext\n\n> quote\n\n---\n\n```js\nlet a;\n  b\n```\n";
        const std::vector<MarkdownBlock> blocks = ParseMarkdown(text);
        Assert::AreEqual<size_t>(5, blocks.size());
        Assert::IsTrue(blocks[0].kind == Block::Heading && blocks[0].level == 1);
        Assert::AreEqual<std::wstring>(L"Title", blocks[0].spans.at(0).text);
        Assert::AreEqual<std::wstring>(L"Some text", blocks[1].spans.at(0).text);
        Assert::IsTrue(blocks[2].kind == Block::Quote && blocks[2].children.at(0).kind == Block::Paragraph);
        Assert::IsTrue(blocks[3].kind == Block::Rule);
        Assert::AreEqual<std::wstring>(L"js", blocks[4].language);
        Assert::AreEqual<std::string>("let a;\n  b\n", blocks[4].code);
        // Where the texts are, for scrolling together.
        Assert::AreEqual(text.find("Title"), blocks[0].position.value());
        Assert::AreEqual(text.find("quote"), blocks[2].position.value());
        Assert::IsFalse(blocks[3].position.has_value());
        Assert::AreEqual(text.find("let"), blocks[4].position.value());
        Assert::IsTrue(ParseMarkdown("").empty());
    }

    TEST_METHOD(ReadsFormats)
    {
        const MarkdownBlock block =
            First("a **b *c*** ~~d~~ `e*` [f](g.md) &amp;&#65;&unknown; <b>h</b>  \ni");
        const std::vector<MarkdownSpan>& spans = block.spans;
        Assert::IsTrue(spans.at(1) == MarkdownSpan{.text = L"b ", .isBold = true});
        Assert::IsTrue(spans.at(2) == MarkdownSpan{.text = L"c", .isBold = true, .isItalic = true});
        Assert::IsTrue(spans.at(4) == MarkdownSpan{.text = L"d", .isStruckOut = true});
        Assert::IsTrue(spans.at(6) == MarkdownSpan{.kind = Span::Code, .text = L"e*"});
        Assert::IsTrue(spans.at(8) == MarkdownSpan{.text = L"f", .link = L"g.md"});
        Assert::AreEqual<std::wstring>(L" &A&unknown; ", spans.at(9).text);
        Assert::IsTrue(spans.at(10) == MarkdownSpan{.text = L"h", .isBold = true});
        Assert::IsTrue(spans.at(11).kind == Span::LineBreak);
        Assert::AreEqual<std::wstring>(L"i", spans.at(12).text);
    }

    TEST_METHOD(ReadsLists)
    {
        const MarkdownBlock tight = First("- a\n  - b\n- [x] c\n- [ ] d\n");
        Assert::IsTrue(tight.kind == Block::List && !tight.firstNumber);
        const MarkdownBlock& first = tight.children.at(0);
        Assert::IsTrue(first.children.at(0).kind == Block::Paragraph);
        Assert::AreEqual<std::wstring>(L"a", first.children[0].spans.at(0).text);
        Assert::IsTrue(first.children.at(1).kind == Block::List);
        Assert::IsFalse(first.isDone.has_value());
        Assert::IsTrue(tight.children.at(1).isDone == true);
        Assert::IsTrue(tight.children.at(2).isDone == false);
        const MarkdownBlock numbers = First("3. a\n\n4. b\n");
        Assert::AreEqual(3u, numbers.firstNumber.value());
        Assert::AreEqual<std::wstring>(L"b", numbers.children.at(1).children.at(0).spans.at(0).text);
    }

    TEST_METHOD(FindsTasks)
    {
        const std::string text = "\xC3\xA4\n\n- [ ] a\n  1. [X] b\n- c\n\n> - [x] d\n\n## [ ] 1. *e*\n";
        std::vector<MarkdownBlock> blocks = ParseMarkdown(text);
        const auto markOf = [&](size_t block, size_t number) {
            const MarkdownBlock* const task = FindTask(blocks.at(block), number);
            Assert::IsNotNull(task);
            Assert::AreEqual(*task->isDone, text.at(task->taskMark) != ' ');
            return text.substr(task->taskMark - 1, 5);
        };
        Assert::AreEqual<std::string>("[ ] a", markOf(1, 0));
        Assert::AreEqual<std::string>("[X] b", markOf(1, 1));
        Assert::IsNull(FindTask(blocks[1], 2));
        Assert::IsNull(FindTask(blocks[0], 0));
        Assert::AreEqual<std::string>("[x] d", markOf(2, 0));
        Assert::AreEqual<std::string>("[ ] 1", markOf(3, 0));
        Assert::AreEqual<std::wstring>(L"1. ", blocks[3].spans.at(0).text);
        // As GitHub calls it, where the brackets are a part of the text.
        Assert::AreEqual<std::wstring>(L"--1-e", AnchorOf(blocks[3]));
    }

    TEST_METHOD(KeepsHeadingsThatAreNoTasks)
    {
        for (const char* text : {"# \\[ ] a", "# &#91; ] a", "# [ ]", "# [ ]a", "# a [ ] b", "# `[ ] a`",
                                 "# [x](b) a", "# [y] a", "#"})
        {
            Assert::IsFalse(First(text).isDone.has_value());
        }
        Assert::AreEqual<std::wstring>(L"[ ] a", First("# \\[ ] a").spans.at(0).text);
    }

    TEST_METHOD(ReadsTables)
    {
        const MarkdownBlock table = First("| a | b |\n|:-:|--:|\n| 1 | **2** |\n");
        Assert::IsTrue(table.kind == Block::Table);
        Assert::AreEqual<size_t>(2, table.children.size());
        const MarkdownBlock& head = table.children[0].children.at(0);
        Assert::IsTrue(head.isInHeader && head.side == MarkdownBlock::Side::Center);
        const MarkdownBlock& cell = table.children[1].children.at(1);
        Assert::IsTrue(!cell.isInHeader && cell.side == MarkdownBlock::Side::Right);
        Assert::IsTrue(cell.spans.at(0).isBold);
    }

    TEST_METHOD(ReadsPictures)
    {
        const MarkdownBlock block = First("[![A *b*](c.png)](https://d.e) f");
        Assert::IsTrue(
            block.spans.at(0) ==
            MarkdownSpan{.kind = Span::Picture, .text = L"A b", .link = L"https://d.e", .source = L"c.png"});
        Assert::AreEqual<std::wstring>(L" f", block.spans.at(1).text);
    }

    TEST_METHOD(ReadsHtmlAroundMarkdown)
    {
        const std::string text =
            "<div align=\"center\">\n\n<img src=\"a.svg\" width=\"112\" alt=\"Logo\">\n\n# Title\n\n"
            "[![B](https://b.c/d)](e.md)\n\n</div>\n\nafter\n";
        const std::vector<MarkdownBlock> blocks = ParseMarkdown(text);
        Assert::AreEqual<size_t>(4, blocks.size());
        Assert::IsTrue(
            blocks[0].spans.at(0) ==
            MarkdownSpan{.kind = Span::Picture, .text = L"Logo", .source = L"a.svg", .width = 112});
        Assert::AreEqual(text.find("<img"), blocks[0].position.value());
        Assert::IsTrue(blocks[1].kind == Block::Heading);
        for (size_t index = 0; index < 3; ++index)
        {
            Assert::IsTrue(blocks[index].side == MarkdownBlock::Side::Center);
        }
        Assert::IsTrue(blocks[3].side == MarkdownBlock::Side::Left);
    }

    TEST_METHOD(ReadsHtmlBlocks)
    {
        const std::vector<MarkdownBlock> blocks =
            ParseMarkdown("<h1 align=center>A &amp;\n  <em>b</em></h1>\n<p>c<br>d <a href='e.md'>f</a> <a "
                          "href='g'>h</a></p><hr>"
                          "<ul><li>i<li>j</ul><!-- hidden --><script>alert(1)</script>\n\n"
                          "<details><summary>More</summary>\n\n- k\n\n</details>\n");
        Assert::AreEqual<size_t>(7, blocks.size());
        Assert::IsTrue(blocks[0].kind == Block::Heading && blocks[0].level == 1);
        Assert::AreEqual<std::wstring>(L"A & ", blocks[0].spans.at(0).text);
        Assert::IsTrue(blocks[0].spans.at(1) == MarkdownSpan{.text = L"b", .isItalic = true});
        const std::vector<MarkdownSpan>& spans = blocks[1].spans;
        Assert::IsTrue(spans.at(1).kind == Span::LineBreak);
        Assert::IsTrue(spans.at(3) == MarkdownSpan{.text = L"f", .link = L"e.md"});
        Assert::AreEqual<std::wstring>(L" ", spans.at(4).text);
        Assert::IsTrue(blocks[2].kind == Block::Rule);
        Assert::AreEqual<std::wstring>(L"\u2022 i", blocks[3].spans.at(0).text);
        Assert::AreEqual<std::wstring>(L"\u2022 j", blocks[4].spans.at(0).text);
        Assert::IsTrue(blocks[5].spans.at(0) == MarkdownSpan{.text = L"More", .isBold = true});
        Assert::IsTrue(blocks[6].kind == Block::List);
    }

    TEST_METHOD(KeepsWhatIsNoKnownHtml)
    {
        Assert::AreEqual<std::wstring>(L"a <version> b < c", First("a <version> b < c").spans.at(0).text);
        Assert::AreEqual<std::wstring>(L"<b>", First("`<b>`").spans.at(0).text);
        // Not closed, not opened, or cut off.
        Assert::IsTrue(First("<b>a").spans.at(0).isBold);
        Assert::IsFalse(ParseMarkdown("<b>a\n\nb").at(1).spans.at(0).isBold);
        Assert::AreEqual<size_t>(1, ParseMarkdown("</div></b></p>\n\na").size());
        Assert::AreEqual<std::wstring>(L"<img src=\"a", First("<div><img src=\"a").spans.at(0).text);
        // What a list opens ends with it.
        const std::vector<MarkdownBlock> blocks = ParseMarkdown("- <center>\n\n  a\n\nb");
        Assert::IsTrue(blocks.at(0).children.at(0).children.at(0).side == MarkdownBlock::Side::Center);
        Assert::IsTrue(blocks.at(1).side == MarkdownBlock::Side::Left);
    }

    TEST_METHOD(ReadsNotices)
    {
        using enum MarkdownBlock::Notice;
        const MarkdownBlock warning = First("> [!WARNING]\n> Text\n> more");
        Assert::IsTrue(warning.notice == Warning);
        Assert::AreEqual<std::wstring>(L"Text more", warning.children.at(0).spans.at(0).text);
        const MarkdownBlock tip = First("> [!tip]\n>\n> - a");
        Assert::IsTrue(tip.notice == Tip);
        Assert::IsTrue(tip.children.size() == 1 && tip.children[0].kind == Block::List);
        for (const char* text : {"> [!WARNING] a", "> a\n> [!NOTE]", "> [!OTHER]\n> a", "> **[!NOTE]**\n> a"})
        {
            Assert::IsFalse(First(text).notice.has_value());
        }
    }

    TEST_METHOD(TurnsTextOfDrawingsIntoPaths)
    {
        const auto badge = PrepareSvg(
            "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"92\" height=\"20\"><g fill=\"#fff\" "
            "text-anchor=\"middle\" font-family=\"NoSuchFont,Verdana\" font-size=\"110\"><text x=\"300\" "
            "y=\"140\" "
            "transform=\"scale(.1)\" textLength=\"400\">A&amp;b</text><rect width=\"1\"/></g></svg>");
        Assert::IsTrue(badge.has_value());
        Assert::AreEqual(92.0, badge->width);
        Assert::IsTrue(badge->svg.find("<text") == std::string::npos);
        Assert::IsTrue(badge->svg.find("<path transform=\"scale(.1)\" d=\"M") != std::string::npos);
        Assert::IsTrue(badge->svg.find("<rect") != std::string::npos);
        Assert::AreEqual(128.0, PrepareSvg("<svg viewBox=\"0 0 128 64\"/>")->width);
        for (const char* broken : {"", "text", "<html/>", "<svg><g></svg>", "<svg"})
        {
            Assert::IsFalse(PrepareSvg(broken).has_value());
        }
    }

    TEST_METHOD(RecognizesDrawingsByContent)
    {
        const std::string drawing = "\xEF\xBB\xBF\n<svg width=\"5\"/>";
        const auto read = ReadPicture(drawing);
        Assert::IsTrue(read && read->isDrawing && read->width == 5);
        const std::string other = "GIF89a";
        Assert::IsTrue(ReadPicture(other) && !ReadPicture(other)->isDrawing);
        const std::string page = "<!doctype html><html>";
        Assert::IsFalse(ReadPicture(page).has_value());
        const TestFolder folder;
        Put(folder.Path() / L"a.svg", drawing);
        Assert::IsTrue(ReadPictureFile((folder.Path() / L"a.svg").wstring()).HasValue());
        Assert::IsFalse(ReadPictureFile((folder.Path() / L"b.svg").wstring()).HasValue());
    }

    TEST_METHOD(PlacesOutlines)
    {
        const TextFont font{.families = L"Segoe UI", .size = 10};
        const auto endOf = [&](std::wstring_view anchor, std::optional<double> length) {
            return OutlineText(font, L"abc", anchor, {.x = 100, .length = length}).end;
        };
        Assert::AreEqual(120.0, endOf(L"start", 20), 0.01);
        Assert::AreEqual(110.0, endOf(L"middle", 20), 0.01);
        Assert::AreEqual(100.0, endOf(L"end", {}), 0.01);
        Assert::IsTrue(OutlineText(font, L"", L"", {}).path.empty());
    }

    TEST_METHOD(LimitsLevels)
    {
        std::string text;
        for (int level = 0; level < 2000; ++level)
        {
            text += level % 2 == 0 ? "> " : "- ";
        }
        const MarkdownBlock block = First(text + "end");
        Assert::IsTrue(DepthOf(block) < 30);
    }

    TEST_METHOD(ComparesContentOnly)
    {
        const std::vector<MarkdownBlock> blocks = ParseMarkdown("a *b*\n\na *b*\n\na b\n");
        Assert::IsTrue(blocks.at(0) == blocks.at(1));
        Assert::IsFalse(blocks.at(1) == blocks.at(2));
    }

    TEST_METHOD(NamesHeadings)
    {
        Assert::AreEqual<std::wstring>(L"whats-new-in-20-ä", AnchorOf(First("## What's `new` in 2.0 Ä?")));
    }

    TEST_METHOD(ReadsLinks)
    {
        const std::wstring document = L"C:\\docs\\a\\readme.md";
        const auto read = [&](std::wstring_view link) { return ReadLink(link, document); };
        Assert::IsTrue(read(L"HTTPS://a.b/c?d#e") == LinkTarget{Target::Web, L"HTTPS://a.b/c?d#e"});
        Assert::IsTrue(read(L"mailto:a@b.c").kind == Target::Web);
        Assert::IsTrue(read(L"www.a.b") == LinkTarget{Target::Web, L"https://www.a.b"});
        Assert::IsTrue(read(L"#my-%C3%A4") == LinkTarget{Target::Heading, L"my-\u00E4"});
        Assert::IsTrue(read(L"../b%20c.md#d") == LinkTarget{Target::File, L"C:\\docs\\b c.md"});
        Assert::IsTrue(read(L"/x/y.md") == LinkTarget{Target::File, L"C:\\x\\y.md"});
        Assert::IsTrue(ReadLink(L"b.md", {}).kind == Target::Other);
        for (const wchar_t* link : {L"javascript:alert(1)", L"file:///C:/a.exe", L"ms-settings:",
                                    L"//server/a.png", L"\\\\server\\share\\a.png", L"D:\\a.png",
                                    L"%5C%5C%3F%5CC:%5Ca.png", L"a.png:b", L"%5C%5Cserver%5Ca.png", L""})
        {
            Assert::IsTrue(read(link).kind == Target::Other, link);
        }
    }

    TEST_METHOD(FindsPictures)
    {
        const TestFolder folder;
        const std::wstring document = (folder.Path() / L"a.md").wstring();
        Put(folder.Path() / L"a b.png", "x");
        Put(folder.Path() / L"c.txt", "x");
        Assert::AreEqual((folder.Path() / L"a b.png").wstring(), FindPicture(L"a%20b.png", document).value());
        for (const wchar_t* source : {L"c.txt", L"missing.png", L"https://a.b/c.png", L"COM1.png"})
        {
            Assert::IsFalse(FindPicture(source, document).has_value(), source);
        }
    }
};

} // namespace tystie::tests
