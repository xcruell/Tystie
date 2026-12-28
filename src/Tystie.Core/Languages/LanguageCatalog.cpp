#include "Languages/LanguageCatalog.h"

#include <algorithm>

#include <wil/result.h>

#include "Languages/AssetFile.h"
#include "Languages/Words.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

using ABI::Windows::Data::Json::IJsonObject;

std::vector<std::wstring> ReadLowerTexts(IJsonObject* object, const wchar_t* name)
{
    std::vector<std::wstring> texts = slipway::ReadTexts(object, name);
    std::ranges::transform(texts, texts.begin(), [](const std::wstring& text) { return ToLower(text); });
    return texts;
}

void ReadStyles(IJsonObject* object, std::map<int, SyntaxRole>& styles)
{
    for (const auto& [role, name] : SyntaxRoleNames)
    {
        for (const std::wstring& number : Split(slipway::ReadText(object, name), L' '))
        {
            styles[std::stoi(number)] = role;
        }
    }
}

LanguageDefinition ReadLanguage(const std::filesystem::path& file, const std::filesystem::path& lexers)
{
    const slipway::JsonObject object = ReadAsset(file);
    LanguageDefinition language;
    language.id = file.stem().wstring();
    language.name = slipway::ReadText(object.get(), L"name");
    language.lexer = slipway::ToUtf8(slipway::ReadText(object.get(), L"lexer"));
    language.extensions = ReadLowerTexts(object.get(), L"extensions");
    language.fileNames = ReadLowerTexts(object.get(), L"fileNames");
    language.firstLines = ReadLowerTexts(object.get(), L"firstLines");
    language.interpreters = ReadLowerTexts(object.get(), L"interpreters");
    for (const std::wstring& words : slipway::ReadTexts(object.get(), L"keywords"))
    {
        language.keywords.push_back(slipway::ToUtf8(words));
    }
    for (const std::wstring& property : slipway::ReadTexts(object.get(), L"properties"))
    {
        const size_t separator = property.find(L'=');
        THROW_HR_IF(E_INVALIDARG, separator == property.npos);
        language.properties.emplace_back(slipway::ToUtf8(property.substr(0, separator)),
                                         slipway::ToUtf8(property.substr(separator + 1)));
    }
    if (!language.lexer.empty())
    {
        const std::wstring lexer = slipway::FromUtf8(language.lexer).value();
        ReadStyles(ReadAsset(lexers / (lexer + L".json")).get(), language.styles);
    }
    if (const slipway::JsonObject own = slipway::ReadChild(object.get(), L"styles"))
    {
        ReadStyles(own.get(), language.styles);
    }
    return language;
}

} // namespace

LanguageCatalog::LanguageCatalog(const std::filesystem::path& assets)
{
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator{assets / L"languages"})
    {
        m_languages.push_back(ReadLanguage(entry.path(), assets / L"lexers"));
    }
    std::ranges::sort(m_languages, [](const LanguageDefinition& first, const LanguageDefinition& second) {
        return lstrcmpiW(first.name.c_str(), second.name.c_str()) < 0;
    });
}

const std::vector<LanguageDefinition>& LanguageCatalog::All() const noexcept
{
    return m_languages;
}

const LanguageDefinition* LanguageCatalog::Find(std::wstring_view id) const noexcept
{
    const auto found = std::ranges::find(m_languages, id, &LanguageDefinition::id);
    return found == m_languages.end() ? nullptr : &*found;
}

const LanguageDefinition* LanguageCatalog::FindByName(std::wstring_view name) const
{
    const std::wstring wanted = ToLower(name);
    if (const LanguageDefinition* language = Find(wanted))
    {
        return language;
    }
    const auto found = std::ranges::find_if(m_languages, [&wanted](const LanguageDefinition& language) {
        return ToLower(language.name) == wanted ||
               std::ranges::find(language.extensions, wanted) != language.extensions.end() ||
               std::ranges::find(language.interpreters, wanted) != language.interpreters.end();
    });
    return found == m_languages.end() ? nullptr : &*found;
}

} // namespace tystie
