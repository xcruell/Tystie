#include <algorithm>
#include <set>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Languages/LanguageDetector.h"
#include "Languages/OfferedFiles.h"
#include "Languages/SyntaxColors.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace tystie::tests
{

namespace
{

const std::filesystem::path Assets{REPOSITORY L"\\assets"};

std::wstring Detect(std::wstring_view path, std::string_view text = {})
{
    static const LanguageCatalog Catalog{Assets};
    const LanguageDefinition* language = DetectLanguage(Catalog, path, text);
    return language ? language->id : L"";
}

void AssertReadable(const slipway::ColorPalette& palette, const SyntaxColors& colors, std::wstring_view style)
{
    const slipway::ColorValue background = slipway::Blend(palette.surface, palette.windowBackground);
    for (const slipway::ColorValue behind : {background, slipway::Blend(palette.surfaceHover, background),
                                             slipway::Blend(palette.selection, background)})
    {
        for (const auto& [role, color] : colors)
        {
            Assert::IsTrue(
                slipway::Contrast(color, behind) >= slipway::TextContrast,
                (std::wstring{style} + L" " + SyntaxRoleNames[static_cast<size_t>(role)].second).c_str());
        }
    }
}

} // namespace

TEST_CLASS(LanguageTests)
{
public:
    TEST_METHOD(EveryOfferedKindHasAnIconAndItsOwnExtensions)
    {
        const auto types = OfferedFiles(LanguageCatalog{Assets}, Assets / L"icons");
        std::set<std::wstring> known;
        for (const slipway::FileType& type : types)
        {
            Assert::IsTrue(std::filesystem::exists(type.icon), type.id.c_str());
            Assert::IsFalse(type.extensions.empty(), type.id.c_str());
            for (const std::wstring& extension : type.extensions)
            {
                Assert::IsTrue(known.insert(extension).second, extension.c_str());
            }
        }
        const auto kind = [&types](const wchar_t* extension) {
            return std::ranges::find_if(types,
                                        [extension](const slipway::FileType& type) {
                                            return std::ranges::find(type.extensions, extension) !=
                                                   type.extensions.end();
                                        })
                ->id;
        };
        Assert::AreEqual(std::wstring{L"text"}, kind(L"txt"));
        Assert::AreEqual(std::wstring{L"config"}, kind(L"yaml"));
        Assert::AreEqual(std::wstring{L"code"}, kind(L"java"));
        Assert::IsFalse(known.contains(L"url"));
    }

    TEST_METHOD(EveryLanguageIsComplete)
    {
        const LanguageCatalog catalog{Assets};
        Assert::IsTrue(catalog.All().size() >= 32);
        std::set<std::wstring> known;
        for (const LanguageDefinition& language : catalog.All())
        {
            Assert::IsFalse(language.name.empty(), language.id.c_str());
            Assert::IsFalse(language.extensions.empty(), language.id.c_str());
            Assert::AreEqual(language.lexer.empty(), language.styles.empty(), language.id.c_str());
            Assert::IsTrue(catalog.Find(language.id) == &language);
            for (const std::wstring& extension : language.extensions)
            {
                Assert::IsTrue(known.insert(L"." + extension).second, extension.c_str());
            }
            for (const std::wstring& name : language.fileNames)
            {
                Assert::IsTrue(known.insert(name).second, name.c_str());
            }
        }
        Assert::IsTrue(catalog.Find(L"unknown") == nullptr);
    }

    TEST_METHOD(EverySampleBelongsToItsLanguage)
    {
        const LanguageCatalog catalog{Assets};
        std::set<std::wstring> seen;
        for (const auto& entry : std::filesystem::directory_iterator{REPOSITORY L"\\tests\\samples"})
        {
            seen.insert(Detect(entry.path().wstring()));
        }
        for (const LanguageDefinition& language : catalog.All())
        {
            Assert::IsTrue(seen.contains(language.id), language.id.c_str());
        }
    }

    TEST_METHOD(KnowsWhatPeopleCallALanguage)
    {
        const LanguageCatalog catalog{Assets};
        for (const auto& [name, id] :
             {std::pair{L"JavaScript", L"javascript"}, std::pair{L"js", L"javascript"},
              std::pair{L"C++", L"cpp"}, std::pair{L"bash", L"shell"}, std::pair{L"yml", L"yaml"},
              std::pair{L"C#", L"csharp"}})
        {
            Assert::AreEqual<std::wstring>(id, catalog.FindByName(name)->id);
        }
        Assert::IsNull(catalog.FindByName(L"unknown"));
        Assert::IsNull(catalog.FindByName(L""));
    }

    TEST_METHOD(DetectsByNameThenByFirstLine)
    {
        Assert::AreEqual(L"cpp", Detect(L"C:\\a.b\\Main.CPP").c_str());
        Assert::AreEqual(L"cmake", Detect(L"C:\\cmakelists.TXT").c_str());
        Assert::AreEqual(L"dockerfile", Detect(L"Dockerfile").c_str());
        Assert::AreEqual(L"properties", Detect(L"C:\\.env").c_str());
        Assert::AreEqual(L"python", Detect(L"C:\\tool", "#!/usr/bin/env -S python3.12 -u\nx").c_str());
        Assert::AreEqual(L"shell", Detect(L"C:\\tool", "#!/bin/bash\r\n").c_str());
        Assert::AreEqual(L"xml", Detect(L"C:\\data", "<?xml version=\"1.0\"?>").c_str());
        Assert::AreEqual(L"html", Detect(L"", "<!DOCTYPE HTML>").c_str());
        // The name counts more than the first line.
        Assert::AreEqual(L"json", Detect(L"a.json", "#!/bin/bash").c_str());
    }

    TEST_METHOD(PrefersPlainTextToAWrongGuess)
    {
        Assert::AreEqual(L"", Detect(L"C:\\notes.txt", "import os").c_str());
        Assert::AreEqual(L"", Detect(L"C:\\folder.py\\file", "").c_str());
        Assert::AreEqual(L"", Detect(L"a", "#!").c_str());
        Assert::AreEqual(L"", Detect(L"a", "#!/usr/bin/env unknown").c_str());
        Assert::AreEqual(L"", Detect(L"a", "\xC3\xA4").c_str());
    }

    TEST_METHOD(EveryColorIsReadable)
    {
        for (const slipway::ColorStyle& style : slipway::ColorStyles())
        {
            for (const std::wstring_view id : {style.id, std::wstring_view{L"general"}})
            {
                AssertReadable(style.dark, LoadSyntaxColors(Assets / L"syntax", id, true), style.name);
                AssertReadable(style.light, LoadSyntaxColors(Assets / L"syntax", id, false), style.name);
            }
            Assert::IsTrue(std::filesystem::exists(Assets / L"syntax" / (std::wstring{style.id} + L".json")));
        }
    }

    TEST_METHOD(CorrectsColorsForOtherBackgrounds)
    {
        const slipway::ColorPalette palette = slipway::CreatePalette({.primary = 0xC04040,
                                                                      .second = 0x40C040,
                                                                      .background = 0x5A1E3C,
                                                                      .text = 0xF0E0E8,
                                                                      .subtext = 0xD0B0C0});
        const slipway::ColorValue background = slipway::Blend(palette.surface, palette.windowBackground);
        const slipway::ColorValue text = slipway::Blend(palette.textPrimary, background);
        SyntaxColors colors = LoadSyntaxColors(Assets / L"syntax", L"custom", true);
        const slipway::ColorValue behind[]{background, slipway::Blend(palette.surfaceHover, background),
                                           slipway::Blend(palette.selection, background)};
        for (auto& [role, color] : colors)
        {
            color = MakeReadable(color, text, behind);
        }
        AssertReadable(palette, colors, L"custom");
        const slipway::ColorValue fine{255, 255, 255, 255};
        Assert::IsTrue(MakeReadable(fine, text, std::span{behind, 1}) == fine);
    }
};

} // namespace tystie::tests
