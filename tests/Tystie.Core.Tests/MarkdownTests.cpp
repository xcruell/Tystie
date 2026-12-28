#include <CppUnitTest.h>

#include <Windows.h>

#include "Markdown/LinkTarget.h"
#include "Markdown/MarkdownDocument.h"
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
        // HTML is never more than text.
        Assert::AreEqual<std::wstring>(L" &A&unknown; <b>h</b>", spans.at(9).text);
        Assert::IsTrue(spans.at(10).kind == Span::LineBreak);
        Assert::AreEqual<std::wstring>(L"i", spans.at(11).text);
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
