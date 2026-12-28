#include "pch.h"
#include "ViewModels/LanguageChoices.h"

#include "Languages/LanguageDetector.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace tystie
{

LanguageChoices::LanguageChoices(const LanguageCatalog& catalog, UserSettings& settings) noexcept
    : m_catalog{catalog}, m_settings{settings}
{
}

const LanguageCatalog& LanguageChoices::Catalog() const noexcept
{
    return m_catalog;
}

std::wstring LanguageChoices::ChosenFor(const std::wstring& path) const
{
    for (const ChosenLanguage& chosen : m_settings.Current().languages)
    {
        if (slipway::IsSamePath(chosen.path, path))
        {
            return chosen.language;
        }
    }
    return {};
}

void LanguageChoices::Choose(const std::wstring& path, const std::wstring& language)
{
    // The oldest ones are forgotten.
    constexpr size_t MostChoices = 200;
    m_settings.Change([&](Settings& settings) {
        std::erase_if(settings.languages, [&path](const ChosenLanguage& chosen) {
            return slipway::IsSamePath(chosen.path, path);
        });
        if (!language.empty())
        {
            settings.languages.insert(settings.languages.begin(), {path, language});
            settings.languages.resize(std::min(settings.languages.size(), MostChoices));
        }
    });
}

const LanguageDefinition* LanguageChoices::Find(const std::wstring& chosen, const std::wstring& path,
                                                std::string_view text) const
{
    if (chosen == PlainText)
    {
        return nullptr;
    }
    const LanguageDefinition* language = m_catalog.Find(chosen);
    return language ? language : DetectLanguage(m_catalog, path, text);
}

} // namespace tystie
