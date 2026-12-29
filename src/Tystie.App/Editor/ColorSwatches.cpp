#include "pch.h"
#include "Editor/ColorSwatches.h"

#include "Language/Texts.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Color codes";
// Files with endless lines would search through all of it whenever something moves.
constexpr size_t MostVisibleText = 64 * 1024;
constexpr size_t MostSwatches = 300;

} // namespace

ColorSwatches::ColorSwatches(slipway::ErrorReporter& errors)
    : m_errors{errors}, m_flyout{errors, [this](uint32_t color) { m_chosen = color; }}
{
    m_flyoutClosed = m_flyout.Element().Closed(
        winrt::auto_revoke, [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Finish(); }); });
}

FrameworkElement ColorSwatches::Element() const
{
    return m_canvas;
}

void ColorSwatches::Show(const EditorView* editor)
{
    if (editor != m_editor)
    {
        m_changing.reset();
    }
    m_editor = editor;
    std::vector<ColorCode> codes;
    if (editor)
    {
        const TextRange visible = editor->VisibleRange();
        if (visible.length <= MostVisibleText)
        {
            codes = FindColorCodes(editor->Text(visible));
            codes.resize(std::min(codes.size(), MostSwatches));
        }
        for (ColorCode& code : codes)
        {
            code.range.start += visible.start;
        }
    }
    while (m_swatches.size() < codes.size())
    {
        AddSwatch();
    }
    const double size = slipway::ThemeResource<double>(L"SwatchSize");
    const double gap = slipway::ThemeResource<double>(L"SwatchGap");
    double left = 0;
    double top = -1;
    for (size_t index = 0; index < m_swatches.size(); ++index)
    {
        Swatch& swatch = m_swatches[index];
        swatch.button.Visibility(index < codes.size() ? Visibility::Visible : Visibility::Collapsed);
        if (index >= codes.size())
        {
            continue;
        }
        const winrt::Windows::Foundation::Rect end = editor->EndOfLine(codes[index].range.start);
        // Several in one line stand beside each other.
        left = end.Y == top ? left + size + gap : end.X + 2 * gap;
        top = end.Y;
        Canvas::SetLeft(swatch.button, left);
        Canvas::SetTop(swatch.button, end.Y + (end.Height - size) / 2);
        if (swatch.code != codes[index])
        {
            swatch.code = codes[index];
            const slipway::ColorValue color = swatch.code.color;
            swatch.fill.Color({color.alpha, color.red, color.green, color.blue});
            Automation::AutomationProperties::SetName(
                swatch.button,
                CurrentTexts().changeColor(slipway::FromUtf8(editor->Text(swatch.code.range)).value()));
        }
    }
}

void ColorSwatches::AddSwatch()
{
    Swatch& swatch = m_swatches.emplace_back();
    swatch.button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"SwatchStyle"));
    swatch.button.Background(swatch.fill);
    swatch.button.Click([this, index = m_swatches.size() - 1](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { Choose(index); });
    });
    m_canvas.Children().Append(swatch.button);
}

void ColorSwatches::Choose(size_t index)
{
    const Swatch& swatch = m_swatches.at(index);
    const slipway::ColorValue color = swatch.code.color;
    m_flyout.Show(static_cast<uint32_t>(color.red << 16 | color.green << 8 | color.blue));
    m_changing = swatch.code.range;
    m_version = m_editor->Version();
    m_chosen.reset();
    m_flyout.Element().ShowAt(swatch.button);
}

void ColorSwatches::Finish()
{
    const auto range = std::exchange(m_changing, std::nullopt);
    const auto chosen = std::exchange(m_chosen, std::nullopt);
    // Another program, or a followed log, may have changed the text meanwhile.
    if (range && chosen && m_editor && !m_editor->IsLocked() && m_editor->Version() == m_version)
    {
        m_editor->Replace({{*range, ReplaceColor(m_editor->Text(*range), *chosen)}});
    }
}

} // namespace tystie
