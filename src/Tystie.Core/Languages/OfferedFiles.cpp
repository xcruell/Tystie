#include "Languages/OfferedFiles.h"

#include <algorithm>
#include <array>

#include <wil/result.h>

namespace tystie
{

namespace
{

// The id is also the name of the icon.
struct Kind
{
    const wchar_t* id;
    const wchar_t* name;
    std::vector<std::wstring_view> languages;
};

constexpr std::wstring_view CodeId = L"code";

const std::array<Kind, 10>& Kinds()
{
    static const std::array<Kind, 10> kinds{{
        {L"text", L"Text", {}},
        {L"markdown", L"Markdown", {L"markdown"}},
        {L"json", L"JSON", {L"json"}},
        {L"log", L"Log", {L"log"}},
        {L"config", L"Config", {L"ini", L"yaml", L"toml", L"properties", L"dockerfile"}},
        {L"web", L"Web", {L"html", L"xml", L"css", L"scss", L"less"}},
        {L"script", L"Script", {L"batch", L"powershell", L"shell"}},
        {L"data", L"SQL", {L"sql"}},
        {L"diff", L"Diff", {L"diff"}},
        // Every other language.
        {CodeId.data(), L"Code", {}},
    }};
    return kinds;
}

std::wstring_view KindOf(const LanguageDefinition& language)
{
    const auto found = std::ranges::find_if(Kinds(), [&language](const Kind& kind) {
        return std::ranges::find(kind.languages, language.id) != kind.languages.end();
    });
    return found == Kinds().end() ? CodeId : found->id;
}

} // namespace

std::vector<slipway::FileType> OfferedFiles(const LanguageCatalog& catalog,
                                            const std::filesystem::path& icons)
{
    std::vector<slipway::FileType> types;
    for (const Kind& kind : Kinds())
    {
        types.push_back({kind.id, kind.name, icons / L"file-types" / (std::wstring{kind.id} + L".ico"), {}});
    }
    types.front().extensions = {L"txt", L"text"};
    for (const LanguageDefinition& language : catalog.All())
    {
        const auto type = std::ranges::find(types, KindOf(language), &slipway::FileType::id);
        FAIL_FAST_IF(type == types.end());
        std::ranges::copy_if(language.extensions, std::back_inserter(type->extensions),
                             // Lead to websites, which nobody wants to see as text after a click.
                             [](const std::wstring& extension) { return extension != L"url"; });
    }
    return types;
}

} // namespace tystie
