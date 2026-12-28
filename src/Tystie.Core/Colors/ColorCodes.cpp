#include "Colors/ColorCodes.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>

#include <wil/result.h>

namespace tystie
{

namespace
{

constexpr std::string_view HexDigits = "0123456789abcdefABCDEF";
constexpr std::string_view Digits = "0123456789";

struct Number
{
    TextRange range;
    double value{};
    bool isPercent{};
};

struct Parsed
{
    size_t length{};
    slipway::ColorValue color;
    // Empty for the notations with #.
    std::vector<Number> numbers;
    bool isHue{};
};

bool IsWordCharacter(char character) noexcept
{
    return (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') ||
           Digits.find(character) != Digits.npos || character == '_' || character == '-' ||
           static_cast<unsigned char>(character) >= 0x80;
}

uint8_t ToByte(double share) noexcept
{
    return static_cast<uint8_t>(std::lround(std::clamp(share, 0.0, 1.0) * 255));
}

unsigned FromHex(std::string_view digits) noexcept
{
    unsigned value = 0;
    std::from_chars(digits.data(), digits.data() + digits.size(), value, 16);
    return value;
}

std::optional<Parsed> ParseHex(std::string_view text)
{
    const size_t end = std::min(text.find_first_not_of(HexDigits, 1), text.size());
    const std::string_view digits = text.substr(1, end - 1);
    if ((digits.size() != 3 && digits.size() != 6 && digits.size() != 8) ||
        (end < text.size() && IsWordCharacter(text[end])))
    {
        return std::nullopt;
    }
    const auto part = [digits](size_t index) {
        return static_cast<uint8_t>(digits.size() == 3 ? FromHex(digits.substr(index, 1)) * 0x11
                                                       : FromHex(digits.substr(index * 2, 2)));
    };
    const uint8_t alpha = digits.size() == 8 ? part(3) : uint8_t{255};
    return Parsed{.length = end, .color = {alpha, part(0), part(1), part(2)}};
}

slipway::ColorValue FromHue(double hue, double saturation, double lightness, uint8_t alpha) noexcept
{
    // See https://www.w3.org/TR/css-color-4/#hsl-to-rgb.
    const auto channel = [&](double offset) {
        const double k = std::fmod(offset + hue / 30, 12.0);
        const double strength = saturation * std::min(lightness, 1 - lightness);
        return ToByte(lightness - strength * std::clamp(std::min(k - 3, 9 - k), -1.0, 1.0));
    };
    return {alpha, channel(0), channel(8), channel(4)};
}

// "12", "12.5%" or "12deg".
std::optional<Number> ParseNumber(std::string_view text, size_t position)
{
    const size_t start = std::min(text.find_first_not_of(' ', position), text.size());
    Number number{.range = {start, 0}};
    const auto [end, error] = std::from_chars(text.data() + start, text.data() + text.size(), number.value,
                                              std::chars_format::fixed);
    if (error != std::errc{} || number.value < 0)
    {
        return std::nullopt;
    }
    size_t next = static_cast<size_t>(end - text.data());
    if (text.substr(next).starts_with('%'))
    {
        number.isPercent = true;
        ++next;
    }
    else if (text.substr(next).starts_with("deg"))
    {
        next += 3;
    }
    number.range.length = next - start;
    return number;
}

std::optional<Parsed> ParseFunction(std::string_view text)
{
    Parsed result;
    size_t position = 0;
    for (const std::string_view name : {"rgba(", "rgb(", "hsla(", "hsl("})
    {
        if (text.starts_with(name))
        {
            result.isHue = name.starts_with('h');
            position = name.size();
        }
    }
    // Longer ones are something else.
    constexpr size_t LongestCode = 80;
    const size_t end = position == 0 ? std::string_view::npos : text.substr(0, LongestCode).find(')');
    if (end == std::string_view::npos)
    {
        return std::nullopt;
    }
    const std::string_view inside = text.substr(0, end);
    while (inside.find_first_not_of(' ', position) != std::string_view::npos)
    {
        const std::optional<Number> number = ParseNumber(inside, position);
        if (!number || result.numbers.size() == 4)
        {
            return std::nullopt;
        }
        result.numbers.push_back(*number);
        position = std::min(inside.find_first_not_of(' ', number->range.End()), inside.size());
        if (position < inside.size() && (inside[position] == ',' || inside[position] == '/'))
        {
            ++position;
        }
        else if (position == number->range.End() && position < inside.size())
        {
            return std::nullopt;
        }
    }
    const std::vector<Number>& numbers = result.numbers;
    if (numbers.size() < 3)
    {
        return std::nullopt;
    }
    uint8_t alpha = 255;
    if (numbers.size() == 4)
    {
        alpha = ToByte(numbers[3].value / (numbers[3].isPercent ? 100 : 1));
    }
    const auto share = [&numbers](size_t index, double whole) {
        return numbers[index].value / (numbers[index].isPercent ? 100 : whole);
    };
    result.color = result.isHue ? FromHue(std::fmod(numbers[0].value, 360.0), std::min(share(1, 100), 1.0),
                                          std::min(share(2, 100), 1.0), alpha)
                                : slipway::ColorValue{alpha, ToByte(share(0, 255)), ToByte(share(1, 255)),
                                                      ToByte(share(2, 255))};
    result.length = end + 1;
    return result;
}

std::optional<Parsed> ParseColor(std::string_view text)
{
    return text.starts_with('#') ? ParseHex(text) : ParseFunction(text);
}

// Hue in degrees, saturation and lightness in percent.
std::array<double, 3> ToHue(double red, double green, double blue) noexcept
{
    const double most = std::max({red, green, blue});
    const double least = std::min({red, green, blue});
    const double range = most - least;
    const double lightness = (most + least) / 2;
    if (range == 0)
    {
        return {0, 0, lightness * 100};
    }
    const double hue = most == red     ? std::fmod((green - blue) / range + 6, 6.0)
                       : most == green ? (blue - red) / range + 2
                                       : (red - green) / range + 4;
    const double saturation = range / (1 - std::abs(2 * lightness - 1));
    return {hue * 60, saturation * 100, lightness * 100};
}

std::string WriteHex(std::string_view code, uint32_t color)
{
    const bool isUpper = code.find_first_of("ABCDEF") != std::string_view::npos;
    std::string digits = std::format("{:06x}", color);
    if (code.size() == 4 && digits[0] == digits[1] && digits[2] == digits[3] && digits[4] == digits[5])
    {
        digits = {digits[0], digits[2], digits[4]};
    }
    if (isUpper)
    {
        std::ranges::transform(digits, digits.begin(), [](char digit) {
            return digit >= 'a' ? static_cast<char>(digit - 'a' + 'A') : digit;
        });
    }
    const std::string_view alpha = code.size() == 9 ? code.substr(7) : std::string_view{};
    return std::format("#{}{}", digits, alpha);
}

} // namespace

std::vector<ColorCode> FindColorCodes(std::string_view text)
{
    std::vector<ColorCode> codes;
    for (size_t position = text.find_first_of("#rh"); position != std::string_view::npos;
         position = text.find_first_of("#rh", position))
    {
        const bool isStart = position == 0 || (!IsWordCharacter(text[position - 1]) &&
                                               text[position - 1] != '#' && text[position - 1] != '&');
        const std::optional<Parsed> parsed = isStart ? ParseColor(text.substr(position)) : std::nullopt;
        if (parsed)
        {
            codes.push_back({{position, parsed->length}, parsed->color});
        }
        position += parsed ? parsed->length : 1;
    }
    return codes;
}

std::string ReplaceColor(std::string_view code, uint32_t color)
{
    if (code.starts_with('#'))
    {
        return WriteHex(code, color);
    }
    const std::optional<Parsed> parsed = ParseFunction(code);
    THROW_HR_IF(E_INVALIDARG, !parsed);
    const double red = (color >> 16 & 0xFF) / 255.0;
    const double green = (color >> 8 & 0xFF) / 255.0;
    const double blue = (color & 0xFF) / 255.0;
    const std::array<double, 3> values =
        parsed->isHue ? ToHue(red, green, blue) : std::array{red * 100, green * 100, blue * 100};
    std::string result{code};
    for (size_t index = values.size(); index-- > 0;)
    {
        const Number& number = parsed->numbers[index];
        const double scale = parsed->isHue || number.isPercent ? 1 : 2.55;
        const std::string_view old = code.substr(number.range.start, number.range.length);
        const std::string_view unit = old.substr(std::min(old.find_first_of("%d"), old.size()));
        result.replace(number.range.start, number.range.length,
                       std::format("{}{}", std::lround(values[index] * scale), unit));
    }
    return result;
}

} // namespace tystie
