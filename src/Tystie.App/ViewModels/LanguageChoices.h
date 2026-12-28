#pragma once

#include "Composition/UserSettings.h"
#include "Languages/LanguageCatalog.h"

namespace tystie
{

// Which language a file has: the one the user has chosen for it, or the one that is recognized.
class LanguageChoices
{
public:
    // Chosen on purpose, unlike a language that is not recognized.
    static constexpr const wchar_t* PlainText = L"plain";

    LanguageChoices(const LanguageCatalog& catalog, UserSettings& settings) noexcept;

    [[nodiscard]] const LanguageCatalog& Catalog() const noexcept;
    // Empty if the language is recognized.
    [[nodiscard]] std::wstring ChosenFor(const std::wstring& path) const;
    void Choose(const std::wstring& path, const std::wstring& language);
    // Null for plain text.
    [[nodiscard]] const LanguageDefinition* Find(const std::wstring& chosen, const std::wstring& path,
                                                 std::string_view text) const;

private:
    const LanguageCatalog& m_catalog;
    UserSettings& m_settings;
};

} // namespace tystie
