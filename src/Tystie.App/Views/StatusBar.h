#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PreviewViewModel.h"

namespace tystie
{

// Where the caret is, and how the active document is saved. Everything can be clicked.
class StatusBar
{
public:
    struct Actions
    {
        std::function<void()> goToLine;
        std::function<void(PreviewPlace)> showPreview;
        std::function<void()> toggleWrap;
    };

    StatusBar(DocumentsViewModel& documents, const PreviewViewModel& preview, const ViewSettings& view,
              Actions actions, slipway::IconProvider& icons, slipway::ErrorReporter& errors);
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
    void ShowPreviewPlaces() const;
    void ShowEncodings() const;
    void ShowLanguages() const;
    void ShowLineEndings() const;

    DocumentsViewModel& m_documents;
    const PreviewViewModel& m_preview;
    // Always the present ones.
    const ViewSettings& m_view;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_bar;
    Field m_place;
    // Only for a text that has one.
    Field m_previewPlace;
    std::function<void(PreviewPlace)> m_showPreview;
    Field m_wrapSwitch;
    Field m_language;
    Field m_lineEnding;
    Field m_encoding;
};

} // namespace tystie
