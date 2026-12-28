#include "pch.h"
#include "Views/MatchMarks.h"

#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using winrt::Microsoft::UI::Xaml::Controls::Border;
using winrt::Microsoft::UI::Xaml::Controls::Canvas;

MatchMarks::MatchMarks()
{
    m_canvas.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"MatchMarksStyle"));
    m_canvas.SizeChanged([this](auto&&, auto&&) { Arrange(); });
}

FrameworkElement MatchMarks::Element() const
{
    return m_canvas;
}

void MatchMarks::Show(std::vector<double> places)
{
    if (places == m_places)
    {
        return;
    }
    m_places = std::move(places);
    const auto marks = m_canvas.Children();
    while (marks.Size() > m_places.size())
    {
        marks.RemoveAtEnd();
    }
    while (marks.Size() < m_places.size())
    {
        const Border mark;
        mark.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"MatchMarkStyle"));
        marks.Append(mark);
    }
    Arrange();
}

void MatchMarks::Arrange() const
{
    const double height = m_canvas.ActualHeight();
    for (uint32_t index = 0; index < m_places.size(); ++index)
    {
        Canvas::SetTop(m_canvas.Children().GetAt(index), m_places[index] * height);
    }
}

} // namespace tystie
