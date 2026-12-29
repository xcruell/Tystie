#include "Markdown/TextOutline.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <numeric>
#include <span>
#include <vector>

#include <Windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wil/com.h>
#include <wil/result.h>
#include <wrl/implements.h>

#pragma comment(lib, "dwrite.lib")

namespace tystie
{

namespace
{

// Writes what DirectWrite draws as the data of an SVG path.
class PathWriter
    : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,
                                          IDWriteGeometrySink>
{
public:
    PathWriter(double x, double y) noexcept : m_x{x}, m_y{y} {}

    [[nodiscard]] const std::string& Path() const noexcept
    {
        return m_path;
    }

    void STDMETHODCALLTYPE SetFillMode(D2D1_FILL_MODE) noexcept override
    {
        // Letters look the same in both ways, apart from a few overlaps.
    }

    void STDMETHODCALLTYPE SetSegmentFlags(D2D1_PATH_SEGMENT) noexcept override {}

    void STDMETHODCALLTYPE BeginFigure(D2D1_POINT_2F start, D2D1_FIGURE_BEGIN) noexcept override
    {
        Add('M', &start, 1);
    }

    void STDMETHODCALLTYPE AddLines(const D2D1_POINT_2F* points, UINT32 count) noexcept override
    {
        Add('L', points, count);
    }

    void STDMETHODCALLTYPE AddBeziers(const D2D1_BEZIER_SEGMENT* curves, UINT32 count) noexcept override
    {
        for (const D2D1_BEZIER_SEGMENT& curve : std::span{curves, count})
        {
            const D2D1_POINT_2F points[]{curve.point1, curve.point2, curve.point3};
            Add('C', points, ARRAYSIZE(points));
        }
    }

    void STDMETHODCALLTYPE EndFigure(D2D1_FIGURE_END) noexcept override
    {
        Append("Z");
    }

    HRESULT STDMETHODCALLTYPE Close() noexcept override
    {
        return m_result;
    }

private:
    void Append(std::string_view text) noexcept
    {
        try
        {
            m_path += text;
        }
        catch (...)
        {
            m_result = wil::ResultFromCaughtException();
        }
    }

    void Add(char command, const D2D1_POINT_2F* points, UINT32 count) noexcept
    {
        try
        {
            m_path += command;
            for (const D2D1_POINT_2F& point : std::span{points, count})
            {
                std::format_to(std::back_inserter(m_path), "{:.3f} {:.3f} ", m_x + point.x, m_y + point.y);
            }
        }
        catch (...)
        {
            m_result = wil::ResultFromCaughtException();
        }
    }

    double m_x;
    double m_y;
    std::string m_path;
    HRESULT m_result{S_OK};
};

std::wstring Trimmed(std::wstring_view name)
{
    constexpr std::wstring_view Around = L" \t\r\n\"'";
    const size_t start = name.find_first_not_of(Around);
    return start == name.npos ? std::wstring{}
                              : std::wstring{name.substr(start, name.find_last_not_of(Around) - start + 1)};
}

wil::com_ptr<IDWriteFontFace> FindFont(const TextFont& wanted)
{
    wil::com_ptr<IDWriteFactory> factory;
    THROW_IF_FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                        reinterpret_cast<IUnknown**>(factory.put())));
    wil::com_ptr<IDWriteFontCollection> fonts;
    THROW_IF_FAILED(factory->GetSystemFontCollection(&fonts));
    // Every Windows has the last one.
    std::wstring_view names = wanted.families;
    std::vector<std::wstring> families;
    while (!names.empty())
    {
        const size_t end = std::min(names.find(L','), names.size());
        families.push_back(Trimmed(names.substr(0, end)));
        names.remove_prefix(std::min(end + 1, names.size()));
    }
    families.push_back(L"Segoe UI");
    for (const std::wstring& name : families)
    {
        UINT32 index = 0;
        BOOL exists = FALSE;
        THROW_IF_FAILED(fonts->FindFamilyName(name.c_str(), &index, &exists));
        if (!exists)
        {
            continue;
        }
        wil::com_ptr<IDWriteFontFamily> family;
        wil::com_ptr<IDWriteFont> font;
        wil::com_ptr<IDWriteFontFace> face;
        THROW_IF_FAILED(fonts->GetFontFamily(index, &family));
        THROW_IF_FAILED(
            family->GetFirstMatchingFont(wanted.isBold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                                         DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL, &font));
        THROW_IF_FAILED(font->CreateFontFace(&face));
        return face;
    }
    THROW_HR(DWRITE_E_NOFONT);
}

std::vector<UINT32> CodePointsOf(std::wstring_view text)
{
    std::vector<UINT32> points;
    for (size_t index = 0; index < text.size(); ++index)
    {
        const wchar_t first = text[index];
        if (IS_HIGH_SURROGATE(first) && index + 1 < text.size() && IS_LOW_SURROGATE(text[index + 1]))
        {
            points.push_back(0x10000 + ((first - 0xD800u) << 10) + (text[++index] - 0xDC00u));
        }
        else
        {
            // SVG shows a line break as a space.
            points.push_back(first == L'\n' || first == L'\r' || first == L'\t' ? L' ' : first);
        }
    }
    return points;
}

} // namespace

TextOutline OutlineText(const TextFont& font, std::wstring_view text, std::wstring_view anchor,
                        const TextPlace& place)
{
    const std::vector<UINT32> points = CodePointsOf(text);
    if (points.empty() || font.size <= 0)
    {
        return {.end = place.x};
    }
    const auto count = static_cast<UINT32>(points.size());
    const auto face = FindFont(font);
    std::vector<UINT16> glyphs(count);
    std::vector<DWRITE_GLYPH_METRICS> metrics(count);
    THROW_IF_FAILED(face->GetGlyphIndicesW(points.data(), count, glyphs.data()));
    THROW_IF_FAILED(face->GetDesignGlyphMetrics(glyphs.data(), count, metrics.data()));
    DWRITE_FONT_METRICS design{};
    face->GetMetrics(&design);
    const double scale = font.size / design.designUnitsPerEm;
    std::vector<float> advances(count);
    std::ranges::transform(metrics, advances.begin(), [scale](const DWRITE_GLYPH_METRICS& glyph) {
        return static_cast<float>(glyph.advanceWidth * scale);
    });
    double length = std::accumulate(advances.begin(), advances.end(), 0.0);
    if (place.length && *place.length > 0)
    {
        // Between the letters, so that they keep their form.
        const auto more = static_cast<float>((*place.length - length) / std::max(count - 1, 1u));
        std::ranges::for_each(advances, [more](float& advance) { advance += more; });
        length = *place.length;
    }
    const double start = place.x - (anchor == L"middle" ? length / 2 : anchor == L"end" ? length : 0);
    const auto writer = Microsoft::WRL::Make<PathWriter>(start, place.y);
    THROW_IF_NULL_ALLOC(writer);
    THROW_IF_FAILED(face->GetGlyphRunOutline(static_cast<float>(font.size), glyphs.data(), advances.data(),
                                             nullptr, count, FALSE, FALSE, writer.Get()));
    THROW_IF_FAILED(writer->Close());
    return {writer->Path(), start + length};
}

} // namespace tystie
