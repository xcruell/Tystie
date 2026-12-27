#pragma once

#include "Slipway/Themes/Icons.h"

namespace tystie
{

// The icons of Slipway and the ones that only Tystie uses.
namespace Icon
{

using namespace slipway::Icon;

inline constexpr slipway::IconName Tystie{L"app/tystie"};
inline constexpr slipway::IconName Text{L"fluent-color/document-text"};
inline constexpr slipway::IconName NewFile{L"fluent-color/document-add"};
inline constexpr slipway::IconName SaveAs{L"fluent-color/drafts"};
inline constexpr slipway::IconName Encoding{L"fluent-color/text-edit-style"};
inline constexpr slipway::IconName LineEndings{L"fluent-color/list-bar"};
inline constexpr slipway::IconName Search{L"custom/search"};
inline constexpr slipway::IconName Redo{L"custom/redo"};
inline constexpr slipway::IconName SelectAll{L"fluent-color/scan-type"};
inline constexpr slipway::IconName GoTo{L"fluent-color/number-symbol-square"};
inline constexpr slipway::IconName Previous{L"custom/arrow-left"};
inline constexpr slipway::IconName Next{L"custom/arrow-right"};

} // namespace Icon

} // namespace tystie
