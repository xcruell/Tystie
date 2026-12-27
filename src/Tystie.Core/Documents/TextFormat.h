#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace tystie
{

// How the bytes of a file stand for text. Inside the program, all text is UTF-8.
struct TextEncoding
{
    static constexpr unsigned Utf8 = 65001;
    static constexpr unsigned Utf16LittleEndian = 1200;
    static constexpr unsigned Utf16BigEndian = 1201;
    static constexpr unsigned Western = 1252;

    // One of Windows.
    unsigned codePage{Utf8};
    bool hasByteOrderMark{};

    [[nodiscard]] bool operator==(const TextEncoding&) const = default;
};

enum class LineEnding
{
    Windows,
    Unix,
    // Before Mac OS X.
    ClassicMac,
};

struct LineEndingCounts
{
    size_t windows{};
    size_t unix{};
    size_t classicMac{};

    [[nodiscard]] bool IsMixed() const noexcept;
    // Empty if there is only one line.
    [[nodiscard]] std::optional<LineEnding> MostFrequent() const noexcept;
};

struct DecodedText
{
    // Without the byte order mark. Line endings stay as they are.
    std::string text;
    TextEncoding encoding;
};

// Guesses the encoding. legacyCodePage is for text that is neither UTF-8 nor UTF-16.
[[nodiscard]] unsigned DetectCodePage(std::string_view bytes, unsigned legacyCodePage);

// Empty if the bytes are not valid in this encoding, or if saving the text would not result in the same bytes
// again.
[[nodiscard]] std::optional<DecodedText> Decode(std::string_view bytes, unsigned codePage);

struct EncodedText
{
    std::string bytes;
    // Where the first character is that does not exist in the encoding, as a position in the text. bytes are
    // not complete then.
    std::optional<size_t> firstLoss;
};

// text has to be valid UTF-8.
[[nodiscard]] EncodedText Encode(std::string_view text, TextEncoding encoding);

[[nodiscard]] LineEndingCounts CountLineEndings(std::string_view text) noexcept;

} // namespace tystie
