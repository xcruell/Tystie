#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace tystie
{

// A drawing in a form that WinUI can show.
struct SvgDrawing
{
    std::string svg;
    // In effective pixels. 0 if the drawing does not say it.
    double width{};
};

// WinUI leaves out every text in a drawing, which would make badges useless. So each text becomes a path.
// Empty if it is no SVG. Never loads anything that the drawing refers to.
[[nodiscard]] std::optional<SvgDrawing> PrepareSvg(std::string_view svg);

} // namespace tystie
