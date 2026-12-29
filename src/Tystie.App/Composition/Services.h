#pragma once

#include "Composition/UserSettings.h"
#include "Languages/OfferedFiles.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway.Core/Platform/PlatformCapabilities.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Files/FileChooser.h"
#include "Slipway.Core/Themes/DesktopWallpaper.h"
#include "Slipway.Core/Updates/UpdateService.h"
#include "Slipway/Commands/CustomShortcuts.h"
#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Composition/LanguageChange.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/CollapsibleSections.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Controls/Notices.h"
#include "Slipway/Controls/PagePlace.h"
#include "Slipway/Controls/WheelScrolling.h"
#include "Slipway/Themes/BackgroundImage.h"
#include "Slipway/Themes/IconProvider.h"
#include "Slipway/Themes/ThemeService.h"
#include "Slipway/Updates/UpdateViewModel.h"
#include "ViewModels/DocumentsViewModel.h"
#include "ViewModels/CompareViewModel.h"
#include "ViewModels/FolderSearchViewModel.h"
#include "ViewModels/PreviewPictures.h"
#include "ViewModels/PreviewViewModel.h"
#include "ViewModels/SearchViewModel.h"
#include "ViewModels/SessionViewModel.h"

namespace tystie
{

// Everything that lives as long as the program, in the order of the dependencies.
struct Services
{
    slipway::PlatformCapabilities platform{slipway::PlatformCapabilities::Detect()};
    slipway::Logger logger{slipway::LogDirectory(Identity), Identity};
    slipway::ErrorReporter errors{logger, Identity};
    slipway::ShellThread shellThread{[this] { errors.ReportCurrentException(L"Windows shell"); }};
    slipway::DesktopWallpaper wallpaper{shellThread};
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
    // Images that the user has chosen for tabs.
    slipway::IconStore iconStore{slipway::LocalDataDirectory(Identity) / L"icons"};
    slipway::DialogQueue dialogs{errors};
    slipway::FileChooser chooser{settings, files, icons, dialogs, errors};
    slipway::Notices notices{errors};
    slipway::WheelScrolling scrolling{settings, errors};
    slipway::CollapsibleSections sections{settings, errors};
    slipway::PagePlace settingsPlace;
    slipway::UpdateService updateService{Identity, internetThread, files, slipway::UpdateDirectory(Identity)};
    slipway::UpdateViewModel updates{Identity, slipway::VersionNumber::Parse(Version).value(), updateService,
                                     errors};
    LanguageCatalog catalog{AssetDirectory()};
    LanguageChoices languages{catalog, settings};
    DocumentsViewModel documents{recentFiles, languages, notices, errors};
    SearchViewModel search{documents, notices, errors};
    FolderSearchViewModel folderSearch{documents, errors};
    CompareViewModel compare{notices, errors};
    PreviewViewModel preview{documents, settings, errors};
    PreviewPictures previewPictures{errors};
    SessionViewModel session{slipway::LocalDataDirectory(Identity) / L"session", documents, notices, errors};

    [[nodiscard]] std::vector<slipway::FileType> OfferedFiles() const
    {
        return tystie::OfferedFiles(catalog, slipway::ProgramDirectory() / L"icons");
    }
};

} // namespace tystie
