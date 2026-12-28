#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Offers to follow a log, and says so while that happens. Above the text.
class FollowBar
{
public:
    FollowBar(DocumentsViewModel& documents, slipway::IconProvider& icons, slipway::ErrorReporter& errors);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Update() const;

private:
    using Button = winrt::Microsoft::UI::Xaml::Controls::Button;

    [[nodiscard]] Button AddButton(const wchar_t* name, std::function<void()> click);

    DocumentsViewModel& m_documents;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_bar;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_text{nullptr};
    Button m_follow{nullptr};
    Button m_decline{nullptr};
    Button m_toEnd{nullptr};
    Button m_stop{nullptr};
};

} // namespace tystie
