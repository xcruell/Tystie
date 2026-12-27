#include "Documents/EncodingNames.h"

#include <format>

namespace tystie
{

std::span<const TextEncoding> OfferedEncodings() noexcept
{
    static constexpr TextEncoding Encodings[]{
        {TextEncoding::Utf8, false},
        {TextEncoding::Utf8, true},
        {TextEncoding::Utf16LittleEndian, true},
        {TextEncoding::Utf16BigEndian, true},
        {TextEncoding::Western, false},
        {1250, false},
        {1251, false},
        {1253, false},
        {1254, false},
        {1255, false},
        {1256, false},
        {1257, false},
        {1258, false},
        {874, false},
        {932, false},
        {936, false},
        {949, false},
        {950, false},
    };
    return Encodings;
}

std::wstring NameOf(TextEncoding encoding)
{
    switch (encoding.codePage)
    {
    case TextEncoding::Utf8:
        return encoding.hasByteOrderMark ? L"UTF-8 BOM" : L"UTF-8";
    case TextEncoding::Utf16LittleEndian:
        return encoding.hasByteOrderMark ? L"UTF-16 LE BOM" : L"UTF-16 LE";
    case TextEncoding::Utf16BigEndian:
        return encoding.hasByteOrderMark ? L"UTF-16 BE BOM" : L"UTF-16 BE";
    case 932:
        return L"Shift-JIS";
    case 936:
        return L"GBK";
    case 949:
        return L"UHC";
    case 950:
        return L"Big5";
    default:
        return std::format(L"Windows-{}", encoding.codePage);
    }
}

} // namespace tystie
