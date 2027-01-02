#include "Platform/FileManager.h"

#include <Windows.h>
#include <wil/stl.h>
#include <wil/win32_helpers.h>

#include "Slipway.Core/Platform/ProgramRegistration.h"
#include "Slipway.Core/Platform/ProgramStart.h"

namespace tystie
{

namespace
{

constexpr slipway::ProgramIdentity Skerry{L"Skerry", L"xcruell/Skerry"};

} // namespace

bool IsSkerryInstalled()
{
    return slipway::FindInstalled(Skerry).has_value();
}

std::optional<slipway::FileError> ShowInFileManager(const std::wstring& file)
{
    // File names cannot contain quotation marks, and do not end with a backslash.
    const std::wstring quoted = L"\"" + file + L"\"";
    if (const auto skerry = slipway::FindInstalled(Skerry))
    {
        return slipway::StartProgram(*skerry, L"--show " + quoted);
    }
    const auto windows = wil::GetWindowsDirectoryW<std::wstring>();
    return slipway::StartProgram(std::filesystem::path{windows} / L"explorer.exe", L"/select," + quoted);
}

} // namespace tystie
