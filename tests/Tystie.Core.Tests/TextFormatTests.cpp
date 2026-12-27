#include <string>

#include <Windows.h>
#include <CppUnitTest.h>

#include "Documents/TextFormat.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace std::string_literals;

namespace tystie::tests
{

namespace
{

std::string AllBytes()
{
    std::string bytes;
    for (int value = 0; value < 256; ++value)
    {
        bytes += static_cast<char>(value);
    }
    return bytes;
}

// Reads bytes as the program would, and saves them again.
void AssertRoundTrip(const std::string& bytes, unsigned expectedCodePage)
{
    const unsigned codePage = DetectCodePage(bytes, TextEncoding::Western);
    Assert::AreEqual(expectedCodePage, codePage);
    const auto decoded = Decode(bytes, codePage);
    Assert::IsTrue(decoded.has_value());
    const EncodedText encoded = Encode(decoded->text, decoded->encoding);
    Assert::IsFalse(encoded.firstLoss.has_value());
    Assert::IsTrue(bytes == encoded.bytes);
}

} // namespace

TEST_CLASS(TextFormatTests)
{
public:
    TEST_METHOD(KeepsEveryByteOfAnyKnownEncoding)
    {
        AssertRoundTrip("", TextEncoding::Utf8);
        AssertRoundTrip("plain\r\n", TextEncoding::Utf8);
        AssertRoundTrip("gr\xC3\xBC\xC3\x9F \xF0\x9F\x98\x80\n", TextEncoding::Utf8);
        AssertRoundTrip("\xEF\xBB\xBFwith mark", TextEncoding::Utf8);
        AssertRoundTrip("\xEF\xBB\xBF", TextEncoding::Utf8);
        AssertRoundTrip("\xFF\xFEH\0i\0\r\0\n\0"s, TextEncoding::Utf16LittleEndian);
        AssertRoundTrip("\xFE\xFF\0H\0i"s, TextEncoding::Utf16BigEndian);
        AssertRoundTrip("\xFF\xFE"s, TextEncoding::Utf16LittleEndian);
        AssertRoundTrip("gr\xFC\xDF", TextEncoding::Western);
    }

    TEST_METHOD(KeepsBytesWithoutMeaning)
    {
        // Several of them do not exist in Windows-1252.
        const auto decoded = Decode(AllBytes(), TextEncoding::Western);
        Assert::IsTrue(decoded.has_value());
        Assert::IsTrue(AllBytes() == Encode(decoded->text, decoded->encoding).bytes);
    }

    TEST_METHOD(KeepsZerosInText)
    {
        AssertRoundTrip("a\0b\0\0c"s, TextEncoding::Utf8);
    }

    TEST_METHOD(KeepsMixedLineEndings)
    {
        AssertRoundTrip("a\r\nb\nc\rd\n\r\ne", TextEncoding::Utf8);
    }

    TEST_METHOD(RecognizesUtf16WithoutMark)
    {
        AssertRoundTrip("H\0e\0l\0l\0o\0"s, TextEncoding::Utf16LittleEndian);
        AssertRoundTrip("\0H\0e\0l\0l\0o"s, TextEncoding::Utf16BigEndian);
        const auto decoded = Decode("H\0i\0"s, TextEncoding::Utf16LittleEndian);
        Assert::IsFalse(decoded->encoding.hasByteOrderMark);
    }

    TEST_METHOD(RemovesTheMarkFromTheText)
    {
        const auto decoded = Decode("\xEF\xBB\xBFtext", TextEncoding::Utf8);
        Assert::AreEqual("text"s, decoded->text);
        Assert::IsTrue(decoded->encoding.hasByteOrderMark);
    }

    TEST_METHOD(RefusesWhatWouldBeDamaged)
    {
        Assert::IsFalse(Decode("gr\xFC", TextEncoding::Utf8).has_value());
        // Half a character, and half of a surrogate pair.
        Assert::IsFalse(Decode("\xFF\xFEH\0i"s, TextEncoding::Utf16LittleEndian).has_value());
        Assert::IsFalse(Decode("\xFF\xFE\x3D\xD8"s, TextEncoding::Utf16LittleEndian).has_value());
        // A first byte without the second one in Shift-JIS.
        Assert::IsFalse(Decode("\x82", 932).has_value());
    }

    TEST_METHOD(ReadsOtherCodePages)
    {
        Assert::AreEqual("\xD0\x9F\xD1\x80"s, Decode("\xCF\xF0", 1251)->text);
        Assert::AreEqual("\xE3\x81\x82"s, Decode("\x82\xA0", 932)->text);
    }

    TEST_METHOD(FindsTheFirstCharacterThatGetsLost)
    {
        const std::string text = "gr\xC3\xBC\xC3\x9F \xF0\x9F\x98\x80 \xE2\x82\xAC";
        const EncodedText encoded = Encode(text, {TextEncoding::Western, false});
        Assert::AreEqual(size_t{7}, encoded.firstLoss.value());
        // The euro sign exists there.
        Assert::IsFalse(Encode("\xE2\x82\xAC", {TextEncoding::Western, false}).firstLoss.has_value());
        // A similar letter is a loss as well.
        Assert::AreEqual(size_t{0}, Encode("\xC4\x80", {TextEncoding::Western, false}).firstLoss.value());
    }

    TEST_METHOD(ConvertsBetweenEncodings)
    {
        const std::string text = "\xF0\x9F\x98\x80";
        Assert::IsTrue("\xFF\xFE\x3D\xD8\x00\xDE"s ==
                       Encode(text, {TextEncoding::Utf16LittleEndian, true}).bytes);
        Assert::IsTrue("\xD8\x3D\xDE\x00"s == Encode(text, {TextEncoding::Utf16BigEndian, false}).bytes);
        Assert::IsTrue("\xEF\xBB\xBF"s + text == Encode(text, {TextEncoding::Utf8, true}).bytes);
    }

    TEST_METHOD(KeepsLongTextsAcrossPieces)
    {
        // The pieces of a conversion end in the middle of a character here.
        constexpr size_t PieceSize = 16 * 1024 * 1024;
        const std::string emoji = "\xF0\x9F\x98\x80";
        std::string text = "a";
        while (text.size() < PieceSize + 100)
        {
            text += emoji;
        }
        for (const unsigned codePage : {TextEncoding::Utf16LittleEndian, TextEncoding::Utf16BigEndian})
        {
            const EncodedText encoded = Encode(text, {codePage, true});
            Assert::IsTrue(text == Decode(encoded.bytes, codePage)->text);
        }
        Assert::AreEqual(TextEncoding::Utf8, DetectCodePage(text, TextEncoding::Western));
    }

    TEST_METHOD(CountsLineEndings)
    {
        const LineEndingCounts counts = CountLineEndings("a\r\nb\r\nc\nd\re\r");
        Assert::AreEqual(size_t{2}, counts.windows);
        Assert::AreEqual(size_t{1}, counts.unix);
        Assert::AreEqual(size_t{2}, counts.classicMac);
        Assert::IsTrue(counts.IsMixed());
        Assert::IsTrue(LineEnding::Windows == counts.MostFrequent());
        Assert::IsFalse(CountLineEndings("a\nb\n").IsMixed());
        Assert::IsTrue(LineEnding::Unix == CountLineEndings("a\nb\r\nc\n").MostFrequent());
        Assert::IsTrue(LineEnding::ClassicMac == CountLineEndings("\r").MostFrequent());
        Assert::IsFalse(CountLineEndings("one line").MostFrequent().has_value());
    }
};

} // namespace tystie::tests
