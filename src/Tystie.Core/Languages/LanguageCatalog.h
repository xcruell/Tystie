#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Languages/SyntaxRole.h"

namespace tystie
{

// For logs. Lexilla cannot do that. See LogClassifier.
inline constexpr std::string_view OwnLogLexer = "log";

// Everything Tystie knows about a language. Comes from assets/languages, so that a new one needs no code.
struct LanguageDefinition
{
    // The name of its file. Stored in the settings, must never change.
    std::wstring id;
    std::wstring name;
    // As Lexilla calls it, or OwnLogLexer. Empty if the language has no colors.
    std::string lexer;
    // Without the dot. All of these are in lower case.
    std::vector<std::wstring> extensions;
    std::vector<std::wstring> fileNames;
    // How the first line of a file begins.
    std::vector<std::wstring> firstLines;
    // Programs that a line like "#!/usr/bin/env python" may name.
    std::vector<std::wstring> interpreters;
    // Several lists of words separated by spaces, in the order of the lexer.
    std::vector<std::string> keywords;
    std::vector<std::pair<std::string, std::string>> properties;
    // The numbers that the lexer gives to parts of the text.
    std::map<int, SyntaxRole> styles;
};

// All languages, sorted by name. Never changes.
class LanguageCatalog
{
public:
    // assets contains the folders languages and lexers. Throws if a file is not valid, because it belongs to
    // the program.
    explicit LanguageCatalog(const std::filesystem::path& assets);
    LanguageCatalog(const LanguageCatalog&) = delete;
    LanguageCatalog& operator=(const LanguageCatalog&) = delete;

    [[nodiscard]] const std::vector<LanguageDefinition>& All() const noexcept;
    // Null for an unknown one, for example from a newer version.
    [[nodiscard]] const LanguageDefinition* Find(std::wstring_view id) const noexcept;
    // What people call a language: its name, an extension or a program, such as "C++", "js" or "bash".
    [[nodiscard]] const LanguageDefinition* FindByName(std::wstring_view name) const;

private:
    std::vector<LanguageDefinition> m_languages;
};

} // namespace tystie
