#pragma once

#include "Slipway/Controls/Dialog.h"
#include "Slipway/Files/FileChooser.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Asks the user what DocumentsViewModel cannot decide, in dialogs that belong to owner. compare shows the
// active document beside its file.
[[nodiscard]] DocumentQuestions CreateDocumentQuestions(
    winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, std::function<void()> compare,
    const slipway::FileChooser& chooser, slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors);

// chosen gets a line, which starts with 1.
void AskForLine(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const CaretPlace& caret,
                std::function<void(size_t)> chosen, slipway::DialogQueue& dialogs,
                slipway::ErrorReporter& errors);

} // namespace tystie
