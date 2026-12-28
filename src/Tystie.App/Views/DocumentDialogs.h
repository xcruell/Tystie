#pragma once

#include "Slipway/Controls/Dialog.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Asks the user what DocumentsViewModel cannot decide, in dialogs that belong to owner. compare shows the
// active document beside its file.
[[nodiscard]] DocumentQuestions CreateDocumentQuestions(
    winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, std::function<void()> compare,
    slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors);

// chosen gets the paths. Nothing happens if the user cancels.
winrt::fire_and_forget ChooseFiles(winrt::Microsoft::UI::WindowId window,
                                   std::function<void(std::vector<std::wstring>)> chosen,
                                   slipway::ErrorReporter& errors);

// chosen gets a line, which starts with 1.
void AskForLine(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner, const CaretPlace& caret,
                std::function<void(size_t)> chosen, slipway::DialogQueue& dialogs,
                slipway::ErrorReporter& errors);

} // namespace tystie
