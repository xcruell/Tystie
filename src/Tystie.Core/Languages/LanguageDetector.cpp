#include "Languages/LanguageDetector.h"

#include <algorithm>

#include "Languages/Words.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace tystie
{

namespace
{

bool Contains(const std::vector<std::wstring>& texts, std::wstring_view text)
{
    return std::ranges::find(texts, text) != texts.end();
}

// The name of the program in "#!/usr/bin/env -S python3 -u" or "#!/bin/bash".
std::wstring InterpreterIn(std::wstring_view line)
{
    for (const std::wstring& part : Split(line.substr(2), L' '))
    {
        const std::wstring name = part.substr(part.find_last_of(L'/') + 1);
        if (name != L"env" && !name.starts_with(L'-'))
        {
            return name;
        }
    }
    return {};
}

std::wstring FirstLineOf(std::string_view text)
{
    constexpr size_t LongestLine = 200;
    const std::string_view start = text.substr(0, LongestLine);
    std::string_view line = start.substr(0, start.find_first_of("\r\n"));
    // Only this much is compared, and it must not end within a character.
    const auto isAscii = [](char character) { return static_cast<unsigned char>(character) < 0x80; };
    line = line.substr(0, static_cast<size_t>(std::ranges::find_if_not(line, isAscii) - line.begin()));
    return ToLower(slipway::FromUtf8(line).value());
}

} // namespace

const LanguageDefinition* DetectLanguage(const LanguageCatalog& catalog, std::wstring_view path,
                                         std::string_view text)
{
    const auto findIf = [&catalog](auto matches) {
        const auto found = std::ranges::find_if(catalog.All(), matches);
        return found == catalog.All().end() ? nullptr : &*found;
    };
    const std::wstring name = ToLower(path.substr(path.find_last_of(L'\\') + 1));
    const auto* language =
        findIf([&name](const LanguageDefinition& candidate) { return Contains(candidate.fileNames, name); });
    if (const size_t dot = name.find_last_of(L'.'); !language && dot != name.npos)
    {
        language = findIf([extension = name.substr(dot + 1)](const LanguageDefinition& candidate) {
            return Contains(candidate.extensions, extension);
        });
    }
    if (language)
    {
        return language;
    }
    const std::wstring line = FirstLineOf(text);
    if (line.starts_with(L"#!"))
    {
        std::wstring interpreter = InterpreterIn(line);
        // "python3.12" is Python as well.
        interpreter.resize(interpreter.find_last_not_of(L"0123456789.") + 1);
        return findIf([&interpreter](const LanguageDefinition& candidate) {
            return Contains(candidate.interpreters, interpreter);
        });
    }
    return findIf([&line](const LanguageDefinition& candidate) {
        return std::ranges::any_of(candidate.firstLines,
                                   [&line](const std::wstring& start) { return line.starts_with(start); });
    });
}

} // namespace tystie
