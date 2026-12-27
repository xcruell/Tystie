#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/DocumentsViewModel.h"

namespace tystie
{

// Where the caret is, and how the active document is saved. Everything can be clicked.
class StatusBar
{
public:
    StatusBar(DocumentsViewModel& documents, std::function<void()> goToLine, slipway::IconProvider& icons,
              slipway::ErrorReporter& errors);
    StatusBar(const StatusBar&) = delete;
    StatusBar& operator=(const StatusBar&) = delete;

    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Grid& Element() const noexcept;
    void Update();

private:
    struct Field
    {
        winrt::Microsoft::UI::Xaml::Controls::Button button;
        winrt::Microsoft::UI::Xaml::Controls::TextBlock text{nullptr};
    };

    [[nodiscard]] Field AddField(int column, const wchar_t* name, std::function<void()> click);
    static void Show(const Field& field, std::wstring_view text);
    void ShowEncodings() const;
    void ShowLineEndings() const;

    DocumentsViewModel& m_documents;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_bar;
    Field m_place;
    Field m_lineEnding;
    Field m_encoding;
};

} // namespace tystie
