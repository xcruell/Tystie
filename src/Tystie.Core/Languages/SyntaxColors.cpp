#include "Languages/SyntaxColors.h"

#include <algorithm>
#include <format>

#include <wil/result.h>

#include "Languages/AssetFile.h"

namespace tystie
{

SyntaxColors LoadSyntaxColors(const std::filesystem::path& folder, std::wstring_view styleId, bool isDark)
{
    std::filesystem::path file = folder / std::format(L"{}.json", styleId);
    if (!std::filesystem::exists(file))
    {
        file = folder / L"general.json";
    }
    const slipway::JsonObject both = ReadAsset(file);
    const slipway::JsonObject object = slipway::ReadChild(both.get(), isDark ? L"dark" : L"light");
    SyntaxColors colors;
    for (const auto& [role, name] : SyntaxRoleNames)
    {
        if (role == SyntaxRole::Text)
        {
            continue;
        }
        const auto value = object ? slipway::ReadColor(object.get(), name) : std::nullopt;
        THROW_HR_IF_MSG(HRESULT_FROM_WIN32(ERROR_FILE_CORRUPT), !value, "%ls lacks %ls", file.c_str(), name);
        colors[role] = {255, static_cast<uint8_t>(*value >> 16), static_cast<uint8_t>(*value >> 8),
                        static_cast<uint8_t>(*value)};
    }
    return colors;
}

slipway::ColorValue MakeReadable(slipway::ColorValue color, slipway::ColorValue text,
                                 std::span<const slipway::ColorValue> backgrounds) noexcept
{
    constexpr int Steps = 10;
    const auto isReadable = [backgrounds](slipway::ColorValue candidate) {
        return std::ranges::all_of(backgrounds, [candidate](slipway::ColorValue background) {
            return slipway::Contrast(candidate, background) >= slipway::TextContrast;
        });
    };
    slipway::ColorValue result = color;
    for (int step = 1; step <= Steps && !isReadable(result); ++step)
    {
        slipway::ColorValue share = text;
        share.alpha = static_cast<uint8_t>(255 * step / Steps);
        result = slipway::Blend(share, color);
    }
    return result;
}

} // namespace tystie
