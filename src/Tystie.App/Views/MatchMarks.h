#pragma once

namespace tystie
{

// Small lines beside the scroll bar that show where something is in the whole text.
class MatchMarks
{
public:
    // As many as fit onto a screen beside each other.
    static constexpr size_t Most = 400;

    MatchMarks();

    // To be laid over the editor.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Shares of the height from 0 to 1.
    void Show(std::vector<double> places);

private:
    void Arrange() const;

    winrt::Microsoft::UI::Xaml::Controls::Canvas m_canvas;
    std::vector<double> m_places;
};

} // namespace tystie
