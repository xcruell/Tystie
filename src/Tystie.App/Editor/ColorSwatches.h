#pragma once

#include "Colors/ColorCodes.h"
#include "Editor/EditorView.h"
#include "Slipway/Controls/ColorButton.h"

namespace tystie
{

// Shows the colors of the color codes in the visible lines, behind the end of each line. Covers the editor.
class ColorSwatches
{
public:
    explicit ColorSwatches(slipway::ErrorReporter& errors);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Null for none. Call it whenever the text or the visible part has changed.
    void Show(const EditorView* editor);

private:
    struct Swatch
    {
        winrt::Microsoft::UI::Xaml::Controls::Button button;
        winrt::Microsoft::UI::Xaml::Media::SolidColorBrush fill;
        ColorCode code;
    };

    void AddSwatch();
    void Choose(size_t index);
    // Writes the color that was chosen into the text.
    void Finish();

    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Canvas m_canvas;
    std::vector<Swatch> m_swatches;
    const EditorView* m_editor{};
    slipway::ColorFlyout m_flyout;
    // The window may close while the flyout is open.
    winrt::Microsoft::UI::Xaml::Controls::Primitives::FlyoutBase::Closed_revoker m_flyoutClosed;
    // While the user chooses.
    std::optional<TextRange> m_changing;
    uint64_t m_version{};
    std::optional<uint32_t> m_chosen;
};

} // namespace tystie
