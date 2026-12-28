#pragma once

#include "Slipway.Core/Shell/FileChooser.h"
#include "Slipway/Controls/CommandMenu.h"
#include "ViewModels/CompareViewModel.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// What the active document can be compared with: its file, another file, or another tab.
class CompareSources
{
public:
    // show runs as soon as both texts are there.
    CompareSources(DocumentsViewModel& documents, CompareViewModel& compare, slipway::FileChooser& chooser,
                   winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher, std::function<void()> show,
                   slipway::ErrorReporter& errors);

    // The menu must not outlive the program, but it may outlive this.
    void AddTo(slipway::CommandMenu& menu) const;
    // Nothing happens for a text that has no file.
    void CompareWithSaved() const;

private:
    // Copies stay valid when the window is gone.
    struct Parts
    {
        DocumentsViewModel& documents;
        CompareViewModel& compare;
        slipway::FileChooser& chooser;
        winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher;
        std::function<void()> show;
        slipway::ErrorReporter& errors;
    };

    static void CompareWithSaved(const Parts& parts);
    static void CompareWithFile(const Parts& parts);

    Parts m_parts;
};

} // namespace tystie
