#include "Markdown/MarkdownDocument.h"

#include <exception>
#include <tuple>

#include <Windows.h>
#include <wil/result.h>

#include <md4c.h>

#include "Languages/Words.h"
#include "Markdown/MarkdownTree.h"

namespace tystie
{

namespace
{

struct Parsing
{
    MarkdownTree tree;
    std::exception_ptr error;
};

// md4c is written in C, so no exception may pass through it.
template <typename Action> int Run(void* parsing, const Action& action) noexcept
{
    auto& current = *static_cast<Parsing*>(parsing);
    try
    {
        action(current.tree);
        return 0;
    }
    catch (...)
    {
        current.error = std::current_exception();
        return 1;
    }
}

} // namespace

bool MarkdownBlock::operator==(const MarkdownBlock& other) const
{
    const auto content = [](const MarkdownBlock& block) {
        return std::tie(block.kind, block.level, block.firstNumber, block.isDone, block.notice, block.side,
                        block.isInHeader, block.language, block.code, block.spans, block.children);
    };
    return content(*this) == content(other);
}

std::vector<MarkdownBlock> ParseMarkdown(std::string_view text)
{
    THROW_HR_IF(E_INVALIDARG, text.size() > UINT_MAX);
    MD_PARSER parser{};
    parser.flags = MD_FLAG_PERMISSIVEAUTOLINKS | MD_FLAG_TABLES | MD_FLAG_STRIKETHROUGH | MD_FLAG_TASKLISTS;
    parser.enter_block = [](MD_BLOCKTYPE type, void* detail, void* parsing) {
        return Run(parsing, [&](MarkdownTree& tree) { tree.Enter(type, detail); });
    };
    parser.leave_block = [](MD_BLOCKTYPE type, void*, void* parsing) {
        return Run(parsing, [&](MarkdownTree& tree) { tree.Leave(type); });
    };
    parser.enter_span = [](MD_SPANTYPE type, void* detail, void* parsing) {
        return Run(parsing, [&](MarkdownTree& tree) { tree.Enter(type, detail); });
    };
    parser.leave_span = [](MD_SPANTYPE type, void*, void* parsing) {
        return Run(parsing, [&](MarkdownTree& tree) { tree.Leave(type); });
    };
    parser.text = [](MD_TEXTTYPE type, const MD_CHAR* piece, MD_SIZE size, void* parsing) {
        return Run(parsing, [&](MarkdownTree& tree) { tree.Add(type, {piece, size}); });
    };
    Parsing parsing{MarkdownTree{text}, nullptr};
    const int result = md_parse(text.data(), static_cast<MD_SIZE>(text.size()), &parser, &parsing);
    if (parsing.error)
    {
        std::rethrow_exception(parsing.error);
    }
    THROW_HR_IF(E_OUTOFMEMORY, result != 0);
    return parsing.tree.Take();
}

MarkdownBlock* FindTask(MarkdownBlock& outermost, size_t taskNumber)
{
    if (outermost.isDone && outermost.taskNumber == taskNumber)
    {
        return &outermost;
    }
    for (MarkdownBlock& child : outermost.children)
    {
        if (MarkdownBlock* const task = FindTask(child, taskNumber))
        {
            return task;
        }
    }
    return nullptr;
}

std::wstring AnchorOf(const MarkdownBlock& heading)
{
    std::wstring anchor;
    if (heading.isDone)
    {
        // For GitHub, the brackets are a part of the text.
        anchor = *heading.isDone ? L"x-" : L"--";
    }
    for (const MarkdownSpan& span : heading.spans)
    {
        for (const wchar_t character : span.text)
        {
            if (character == L' ')
            {
                anchor += L'-';
            }
            else if (character == L'-' || character == L'_' || IsCharAlphaNumericW(character))
            {
                anchor += character;
            }
        }
    }
    return ToLower(anchor);
}

} // namespace tystie
