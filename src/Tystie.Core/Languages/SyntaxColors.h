#pragma once

#include <filesystem>
#include <map>
#include <span>
#include <string_view>

#include "Languages/SyntaxRole.h"
#include "Slipway.Core/Themes/ColorStyles.h"

namespace tystie
{

// Without SyntaxRole::Text, which has the color of all other text.
using SyntaxColors = std::map<SyntaxRole, slipway::ColorValue>;

// Those that belong to a color style of Slipway, or the general ones if it has none of its own. folder is
// assets/syntax.
[[nodiscard]] SyntaxColors LoadSyntaxColors(const std::filesystem::path& folder, std::wstring_view styleId,
                                            bool isDark);

// Moves color towards text until it is readable in front of all backgrounds. For backgrounds that the user
// has chosen. text has to be readable there.
[[nodiscard]] slipway::ColorValue MakeReadable(slipway::ColorValue color, slipway::ColorValue text,
                                               std::span<const slipway::ColorValue> backgrounds) noexcept;

} // namespace tystie
