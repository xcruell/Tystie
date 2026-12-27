#include "Documents/TextFormat.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include <Windows.h>
#include <wil/result.h>

namespace tystie
{

namespace
{

constexpr std::string_view Utf8Mark = "\xEF\xBB\xBF";
constexpr std::string_view LittleEndianMark = "\xFF\xFE";
constexpr std::string_view BigEndianMark = "\xFE\xFF";

// Windows converts at most 2 GB at once. Pieces also need less memory.
constexpr size_t PieceSize = 16 * 1024 * 1024;

std::string_view MarkOf(unsigned codePage) noexcept
{
    switch (codePage)
    {
    case TextEncoding::Utf8:
        return Utf8Mark;
    case TextEncoding::Utf16LittleEndian:
        return LittleEndianMark;
    case TextEncoding::Utf16BigEndian:
        return BigEndianMark;
    default:
        return {};
    }
}

bool IsUtf16(unsigned codePage) noexcept
{
    return codePage == TextEncoding::Utf16LittleEndian || codePage == TextEncoding::Utf16BigEndian;
}

void SwapBytes(std::wstring& text) noexcept
{
    for (wchar_t& unit : text)
    {
        unit = static_cast<wchar_t>(std::rotl(static_cast<uint16_t>(unit), 8));
    }
}

// Empty if text contains half of a surrogate pair.
std::optional<std::string> ToUtf8(std::wstring_view text)
{
    std::string result;
    while (!text.empty())
    {
        size_t length = std::min(text.size(), PieceSize);
        if (length < text.size() && IS_HIGH_SURROGATE(text[length - 1]))
        {
            --length;
        }
        const int needed = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                                               static_cast<int>(length), nullptr, 0, nullptr, nullptr);
        if (needed == 0)
        {
            THROW_LAST_ERROR_IF(GetLastError() != ERROR_NO_UNICODE_TRANSLATION);
            return std::nullopt;
        }
        const size_t start = result.size();
        result.resize(start + static_cast<size_t>(needed));
        THROW_LAST_ERROR_IF(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(),
                                                static_cast<int>(length), result.data() + start, needed,
                                                nullptr, nullptr) == 0);
        text.remove_prefix(length);
    }
    return result;
}

// Empty if the bytes are not valid in codePage.
std::optional<std::wstring> ToUtf16(std::string_view bytes, unsigned codePage)
{
    if (bytes.empty())
    {
        return std::wstring{};
    }
    const int length = static_cast<int>(bytes.size());
    const int needed = MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, bytes.data(), length, nullptr, 0);
    if (needed == 0)
    {
        THROW_LAST_ERROR_IF(GetLastError() != ERROR_NO_UNICODE_TRANSLATION);
        return std::nullopt;
    }
    std::wstring result(static_cast<size_t>(needed), L'\0');
    THROW_LAST_ERROR_IF(MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, bytes.data(), length,
                                            result.data(), needed) == 0);
    return result;
}

// How much of text belongs to the next piece. A character is never split.
size_t PieceOfUtf8(std::string_view text) noexcept
{
    size_t length = std::min(text.size(), PieceSize);
    while (length < text.size() && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
    {
        --length;
    }
    return length;
}

// In no code page is a line feed the second byte of a character.
size_t PieceOfLines(std::string_view bytes) noexcept
{
    if (bytes.size() <= PieceSize)
    {
        return bytes.size();
    }
    const size_t end = bytes.find('\n', PieceSize);
    return end == std::string_view::npos ? bytes.size() : end + 1;
}

bool IsValidUtf8(std::string_view bytes)
{
    while (!bytes.empty())
    {
        const std::string_view piece = bytes.substr(0, PieceOfUtf8(bytes));
        if (piece.empty() || MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, piece.data(),
                                                 static_cast<int>(piece.size()), nullptr, 0) == 0)
        {
            return false;
        }
        bytes.remove_prefix(piece.size());
    }
    return true;
}

// UTF-16 without a mark is recognized by the zeros that every Latin letter has in the same half.
std::optional<unsigned> GuessUtf16(std::string_view bytes) noexcept
{
    constexpr size_t SampleSize = 4096;
    const std::string_view sample = bytes.substr(0, SampleSize);
    if (bytes.size() % 2 != 0 || sample.size() < 4)
    {
        return std::nullopt;
    }
    size_t firstZeros = 0;
    size_t secondZeros = 0;
    for (size_t index = 0; index + 1 < sample.size(); index += 2)
    {
        firstZeros += sample[index] == '\0' ? 1 : 0;
        secondZeros += sample[index + 1] == '\0' ? 1 : 0;
    }
    const size_t many = sample.size() / 2 * 7 / 10;
    if (secondZeros > many && firstZeros == 0)
    {
        return TextEncoding::Utf16LittleEndian;
    }
    if (firstZeros > many && secondZeros == 0)
    {
        return TextEncoding::Utf16BigEndian;
    }
    return std::nullopt;
}

std::optional<std::string> DecodeUtf16(std::string_view bytes, bool isBigEndian)
{
    if (bytes.size() % sizeof(wchar_t) != 0)
    {
        return std::nullopt;
    }
    std::wstring text(bytes.size() / sizeof(wchar_t), L'\0');
    std::memcpy(text.data(), bytes.data(), bytes.size());
    if (isBigEndian)
    {
        SwapBytes(text);
    }
    return ToUtf8(text);
}

std::optional<std::string> DecodeCodePage(std::string_view bytes, unsigned codePage)
{
    std::string text;
    while (!bytes.empty())
    {
        const size_t length = PieceOfLines(bytes);
        const std::optional<std::wstring> wide = ToUtf16(bytes.substr(0, length), codePage);
        const std::optional<std::string> piece = wide ? ToUtf8(*wide) : std::nullopt;
        if (!piece)
        {
            return std::nullopt;
        }
        text += *piece;
        bytes.remove_prefix(length);
    }
    return text;
}

// Empty if a character does not exist in codePage.
std::optional<std::string> ToCodePage(std::wstring_view text, unsigned codePage)
{
    // Without this flag, Windows would quietly take a similar character instead.
    constexpr DWORD Flags = WC_NO_BEST_FIT_CHARS;
    const int length = static_cast<int>(text.size());
    BOOL hasLoss = FALSE;
    const int needed =
        WideCharToMultiByte(codePage, Flags, text.data(), length, nullptr, 0, nullptr, &hasLoss);
    THROW_LAST_ERROR_IF(needed == 0);
    if (hasLoss)
    {
        return std::nullopt;
    }
    std::string bytes(static_cast<size_t>(needed), '\0');
    THROW_LAST_ERROR_IF(WideCharToMultiByte(codePage, Flags, text.data(), length, bytes.data(), needed,
                                            nullptr, nullptr) == 0);
    return bytes;
}

size_t LengthOfCharacter(std::string_view text) noexcept
{
    size_t length = 1;
    while (length < text.size() && (static_cast<unsigned char>(text[length]) & 0xC0) == 0x80)
    {
        ++length;
    }
    return length;
}

// piece contains at least one character that does not exist in codePage.
size_t FindLoss(std::string_view piece, unsigned codePage)
{
    size_t position = 0;
    while (position < piece.size())
    {
        const size_t length = LengthOfCharacter(piece.substr(position));
        if (!ToCodePage(ToUtf16(piece.substr(position, length), CP_UTF8).value(), codePage))
        {
            break;
        }
        position += length;
    }
    return position;
}

} // namespace

bool LineEndingCounts::IsMixed() const noexcept
{
    return (windows > 0) + (unix > 0) + (classicMac > 0) > 1;
}

std::optional<LineEnding> LineEndingCounts::MostFrequent() const noexcept
{
    if (windows + unix + classicMac == 0)
    {
        return std::nullopt;
    }
    if (windows >= unix && windows >= classicMac)
    {
        return LineEnding::Windows;
    }
    return unix >= classicMac ? LineEnding::Unix : LineEnding::ClassicMac;
}

unsigned DetectCodePage(std::string_view bytes, unsigned legacyCodePage)
{
    for (const unsigned codePage :
         {TextEncoding::Utf8, TextEncoding::Utf16LittleEndian, TextEncoding::Utf16BigEndian})
    {
        if (bytes.starts_with(MarkOf(codePage)))
        {
            return codePage;
        }
    }
    if (const std::optional<unsigned> utf16 = GuessUtf16(bytes))
    {
        return *utf16;
    }
    return IsValidUtf8(bytes) ? TextEncoding::Utf8 : legacyCodePage;
}

std::optional<DecodedText> Decode(std::string_view bytes, unsigned codePage)
{
    const std::string_view mark = MarkOf(codePage);
    const TextEncoding encoding{codePage, !mark.empty() && bytes.starts_with(mark)};
    const std::string_view content = bytes.substr(encoding.hasByteOrderMark ? mark.size() : 0);
    if (codePage == TextEncoding::Utf8)
    {
        return IsValidUtf8(content) ? std::optional{DecodedText{std::string{content}, encoding}}
                                    : std::nullopt;
    }
    std::optional<std::string> text = IsUtf16(codePage)
                                          ? DecodeUtf16(content, codePage == TextEncoding::Utf16BigEndian)
                                          : DecodeCodePage(content, codePage);
    // Some code pages have several bytes for the same character.
    if (!text || Encode(*text, encoding).bytes != bytes)
    {
        return std::nullopt;
    }
    return DecodedText{std::move(*text), encoding};
}

EncodedText Encode(std::string_view text, TextEncoding encoding)
{
    EncodedText result;
    if (encoding.hasByteOrderMark)
    {
        result.bytes = MarkOf(encoding.codePage);
    }
    if (encoding.codePage == TextEncoding::Utf8)
    {
        result.bytes += text;
        return result;
    }
    size_t position = 0;
    while (position < text.size())
    {
        const std::string_view piece = text.substr(position, PieceOfUtf8(text.substr(position)));
        std::optional<std::wstring> wide = ToUtf16(piece, CP_UTF8);
        THROW_HR_IF(E_INVALIDARG, !wide);
        if (IsUtf16(encoding.codePage))
        {
            if (encoding.codePage == TextEncoding::Utf16BigEndian)
            {
                SwapBytes(*wide);
            }
            result.bytes.append(reinterpret_cast<const char*>(wide->data()), wide->size() * sizeof(wchar_t));
        }
        else if (const std::optional<std::string> bytes = ToCodePage(*wide, encoding.codePage))
        {
            result.bytes += *bytes;
        }
        else
        {
            result.firstLoss = position + FindLoss(piece, encoding.codePage);
            return result;
        }
        position += piece.size();
    }
    return result;
}

LineEndingCounts CountLineEndings(std::string_view text) noexcept
{
    LineEndingCounts counts;
    for (size_t index = text.find_first_of("\r\n"); index != std::string_view::npos;
         index = text.find_first_of("\r\n", index + 1))
    {
        if (text[index] == '\n')
        {
            ++counts.unix;
        }
        else if (index + 1 < text.size() && text[index + 1] == '\n')
        {
            ++counts.windows;
            ++index;
        }
        else
        {
            ++counts.classicMac;
        }
    }
    return counts;
}

} // namespace tystie
