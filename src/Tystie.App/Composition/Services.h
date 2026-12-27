#pragma once

#include "ProgramVersion.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway.Core/Platform/PlatformCapabilities.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway.Core/Settings/SettingsFile.h"
#include "Slipway.Core/Shell/FileChooser.h"
#include "Slipway.Core/Themes/DesktopWallpaper.h"
#include "Slipway.Core/Updates/UpdateService.h"
#include "Slipway/Commands/CustomShortcuts.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Composition/LanguageChange.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Composition/UserSettings.h"
#include "Slipway/Controls/CollapsibleSections.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/Notices.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Slipway/Themes/BackgroundImage.h"
#include "Slipway/Themes/IconProvider.h"
#include "Slipway/Themes/ThemeService.h"
#include "Slipway/Updates/UpdateViewModel.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// The only place with the name of the program.
inline constexpr slipway::ProgramIdentity Identity{L"Tystie", L"xcruell/Tystie"};

inline constexpr const wchar_t* Version = L"" TYSTIE_VERSION_TEXT;

struct Settings
{
    slipway::Settings shared;
};

class SettingsStore
{
public:
    [[nodiscard]] slipway::Result<Settings> Load() const;
    [[nodiscard]] std::optional<slipway::FileError> Save(const Settings& settings,
                                                         const Settings* previous) const;

private:
    slipway::SettingsFile m_file{slipway::SettingsFilePath(Identity), Identity};
};

using UserSettings = slipway::StoredSettings<SettingsStore, Settings>;

// Everything that lives as long as the program, in the order of the dependencies.
struct Services
{
    slipway::PlatformCapabilities platform{slipway::PlatformCapabilities::Detect()};
    slipway::Logger logger{slipway::LogDirectory(Identity), Identity};
    slipway::ErrorReporter errors{logger, Identity};
    slipway::ShellThread shellThread{[this] { errors.ReportCurrentException(L"Windows shell"); }};
    slipway::DesktopWallpaper wallpaper{shellThread};
    slipway::ShellThread menuThread{[this] { errors.ReportCurrentException(L"Choice of a file"); }};
    slipway::FileChooser chooser{menuThread};
    slipway::ShellThread operationThread{[this] { errors.ReportCurrentException(L"File operation"); }};
    slipway::FileOperationService files{operationThread, slipway::WindowsDialogs::Show};
    slipway::ShellThread internetThread{[this] { errors.ReportCurrentException(L"Internet"); }};
    UserSettings settings{SettingsStore{}, errors};
    slipway::CustomShortcuts shortcuts{settings};
    slipway::RecentFiles recentFiles{settings};
    slipway::LanguageChange languageChange{settings, errors};
    slipway::ThemeService themes{settings, errors};
    winrt::com_ptr<slipway::BackgroundImage> background{
        winrt::make_self<slipway::BackgroundImage>(settings, errors)};
    slipway::IconProvider icons;
    slipway::DialogQueue dialogs{errors};
    slipway::Notices notices{errors};
    slipway::WheelScrolling scrolling{settings, errors};
    slipway::CollapsibleSections sections{settings, errors};
    slipway::UpdateService updateService{Identity, internetThread, files, slipway::UpdateDirectory(Identity)};
    slipway::UpdateViewModel updates{Identity, slipway::VersionNumber::Parse(Version).value(), updateService,
                                     errors};
    DocumentsViewModel documents{recentFiles, notices, errors};
};

} // namespace tystie
