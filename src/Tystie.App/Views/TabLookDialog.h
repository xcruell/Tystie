#pragma once

#include "Slipway.Core/Domain/TabGroups.h"
#include "Slipway.Core/Platform/IconStore.h"
#include "Slipway/Files/FileChooser.h"
#include "Slipway/Controls/Dialog.h"
#include "Slipway/Themes/IconProvider.h"

namespace tystie
{

struct TabLookServices
{
    const slipway::IconStore& images;
    const slipway::FileChooser& chooser;
    slipway::DialogQueue& dialogs;
    slipway::IconProvider& icons;
    slipway::ErrorReporter& errors;
};

// Null if the look has none.
[[nodiscard]] slipway::IconProvider::ImageSource IconOf(const slipway::TabLook& look,
                                                        const slipway::IconStore& images,
                                                        slipway::IconProvider& icons);

// Asks for the color and the icon of a tab. chosen does not run if the user cancels.
void AskForTabLook(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const std::wstring& tab,
                   const slipway::TabLook& look, std::function<void(const slipway::TabLook&)> chosen,
                   TabLookServices services);

// The same for a group, and its name.
void AskForTabGroup(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const slipway::TabGroup& group,
                    std::function<void(const slipway::TabGroup&)> chosen, TabLookServices services);

} // namespace tystie
