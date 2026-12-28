#include <Windows.h>
#include <CppUnitTest.h>

#include "Colors/ColorCodes.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace tystie::tests
{

namespace
{

void AssertColor(std::string_view code, slipway::ColorValue expected)
{
    const std::wstring message{code.begin(), code.end()};
    const std::string text = "a: " + std::string{code} + ";";
    const std::vector<ColorCode> found = FindColorCodes(text);
    Assert::AreEqual(size_t{1}, found.size(), message.c_str());
    Assert::IsTrue(found.front() == ColorCode{{3, code.size()}, expected}, message.c_str());
}

} // namespace

TEST_CLASS(ColorCodeTests)
{
public:
    TEST_METHOD(ReadsEveryNotation)
    {
        AssertColor("#fff", {255, 255, 255, 255});
        AssertColor("#3A9BF5", {255, 0x3A, 0x9B, 0xF5});
        AssertColor("#3a9bf580", {0x80, 0x3A, 0x9B, 0xF5});
        AssertColor("rgb(1, 2, 3)", {255, 1, 2, 3});
        AssertColor("rgb(1 2 3 / 50%)", {128, 1, 2, 3});
        AssertColor("rgba(100%,0%,300,0.5)", {128, 255, 0, 255});
        AssertColor("hsl(120, 100%, 50%)", {255, 0, 255, 0});
        AssertColor("hsl(33deg 80% 40%)", {255, 184, 110, 20});
        AssertColor("hsla(0, 0%, 50%, 1)", {255, 128, 128, 128});
    }

    TEST_METHOD(IgnoresWhatOnlyLooksSimilar)
    {
        for (const char* text : {"#define",
                                 "#12",
                                 "#1234",
                                 "#1234567",
                                 "&#123;",
                                 "a#fff",
                                 "#fff-x",
                                 "##fff",
                                 "#fffg",
                                 "rgb(1, 2)",
                                 "rgb(1, 2, 3",
                                 "rgb(a, 2, 3)",
                                 "rgb(1, 2, 3, 4, 5)",
                                 "xrgb(1,2,3)",
                                 "rgb(-1, 2, 3)",
                                 "rgb(1x2x3)",
                                 "rgb()",
                                 "r",
                                 "#",
                                 "hsl(\n1,2%,3%)"})
        {
            Assert::AreEqual(size_t{0}, FindColorCodes(text).size(),
                             std::wstring{text, text + strlen(text)}.c_str());
        }
    }

    TEST_METHOD(FindsSeveralInOrder)
    {
        const std::vector<ColorCode> found = FindColorCodes("#fff rgb(0,0,0)#000\n#123456");
        Assert::AreEqual(size_t{4}, found.size());
        Assert::AreEqual(size_t{20}, found.back().range.start);
    }

    TEST_METHOD(KeepsTheNotation)
    {
        const auto replace = [](std::string_view code, uint32_t color) { return ReplaceColor(code, color); };
        Assert::AreEqual("#abc", replace("#fff", 0xAABBCC).c_str());
        Assert::AreEqual("#abccdd", replace("#fff", 0xABCCDD).c_str());
        Assert::AreEqual("#ABCCDD", replace("#FFFFFF", 0xABCCDD).c_str());
        Assert::AreEqual("#abccdd80", replace("#00000080", 0xABCCDD).c_str());
        Assert::AreEqual("rgb( 10,20 , 30 )", replace("rgb( 1,2 , 3 )", 0x0A141E).c_str());
        Assert::AreEqual("rgb(100% 0% 20% / .5)", replace("rgb(1% 2% 3% / .5)", 0xFF0033).c_str());
        Assert::AreEqual("hsl(120deg, 100%, 50%)", replace("hsl(1deg, 2%, 3%)", 0x00FF00).c_str());
    }

    TEST_METHOD(EveryColorSurvivesRgb)
    {
        for (uint32_t color = 0; color < 0x1000000; color += 0x010307)
        {
            const std::string code = ReplaceColor("rgb(0,0,0)", color);
            const slipway::ColorValue read = FindColorCodes(code).at(0).color;
            Assert::AreEqual(color, static_cast<uint32_t>(read.red << 16 | read.green << 8 | read.blue));
        }
    }
};

} // namespace tystie::tests
