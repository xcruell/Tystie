#include "Platform/InstalledFonts.h"

#include <Windows.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace tystie
{

bool IsFontInstalled(const wchar_t* family)
{
    LOGFONTW wanted{.lfCharSet = DEFAULT_CHARSET};
    THROW_HR_IF(E_INVALIDARG, wcscpy_s(wanted.lfFaceName, family) != 0);
    const auto screen = wil::GetDC(nullptr);
    THROW_LAST_ERROR_IF(!screen);
    bool isFound = false;
    EnumFontFamiliesExW(
        screen.get(), &wanted,
        [](const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM result) noexcept {
            *reinterpret_cast<bool*>(result) = true;
            // The first one is enough.
            return 0;
        },
        reinterpret_cast<LPARAM>(&isFound), 0);
    return isFound;
}

} // namespace tystie
