#include "Markdown/SvgDrawing.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#include <vector>

#include <Windows.h>
#include <shlwapi.h>
#include <wil/com.h>
#include <wil/result.h>
#include <xmllite.h>

#include "Markdown/TextOutline.h"
#include "Slipway.Core/Platform/Utf8.h"

#pragma comment(lib, "xmllite.lib")

namespace tystie
{

namespace
{

constexpr double UsualFontSize = 16;
// So deep is no real drawing.
constexpr size_t MostLevels = 256;

struct Attribute
{
    std::wstring prefix;
    std::wstring name;
    std::wstring space;
    std::wstring value;
};

std::optional<double> ReadNumber(std::wstring_view text)
{
    const std::string plain = slipway::ToUtf8(text);
    double number = 0;
    const auto read = std::from_chars(plain.data(), plain.data() + plain.size(), number);
    // Any other unit would need the size of something else.
    const std::string_view unit{read.ptr, plain.data() + plain.size()};
    return read.ec == std::errc{} && (unit.empty() || unit == "px") ? std::optional{number} : std::nullopt;
}

// What an element inherits from those around it.
struct TextLook
{
    std::wstring families;
    double size{UsualFontSize};
    bool isBold{};
    std::wstring anchor;
};

void Read(const std::vector<Attribute>& attributes, TextLook& look)
{
    for (const Attribute& attribute : attributes)
    {
        if (attribute.name == L"font-family")
        {
            look.families = attribute.value;
        }
        else if (attribute.name == L"font-size")
        {
            look.size = ReadNumber(attribute.value).value_or(look.size);
        }
        else if (attribute.name == L"font-weight")
        {
            constexpr double Bold = 600;
            look.isBold = attribute.value == L"bold" || ReadNumber(attribute.value).value_or(0) >= Bold;
        }
        else if (attribute.name == L"text-anchor")
        {
            look.anchor = attribute.value;
        }
    }
}

std::optional<double> NumberOf(const std::vector<Attribute>& attributes, std::wstring_view name)
{
    const auto found = std::ranges::find(attributes, name, &Attribute::name);
    return found == attributes.end() ? std::nullopt : ReadNumber(found->value);
}

// These say where and how to write, which the path already contains.
bool BelongsToText(const Attribute& attribute)
{
    constexpr std::array<std::wstring_view, 8> Names{L"x",          L"y",      L"dx",           L"dy",
                                                     L"textLength", L"rotate", L"lengthAdjust", L"space"};
    return attribute.name.starts_with(L"font-") || attribute.name.starts_with(L"text-") ||
           std::ranges::find(Names, attribute.name) != Names.end();
}

// Copies a drawing, and replaces its texts on the way.
class Converter
{
public:
    Converter(IXmlReader& reader, IXmlWriter& writer) : m_reader{reader}, m_writer{writer} {}

    // False if it is no drawing. The width comes from its first element.
    bool Run(double& width)
    {
        XmlNodeType type{};
        HRESULT result = S_OK;
        bool isFirst = true;
        while ((result = m_reader.Read(&type)) == S_OK)
        {
            if (type != XmlNodeType_Element)
            {
                if (type == XmlNodeType_EndElement)
                {
                    m_looks.pop_back();
                }
                // Comments and declarations are not needed any more.
                if (type == XmlNodeType_EndElement || type == XmlNodeType_Text || type == XmlNodeType_CDATA ||
                    type == XmlNodeType_Whitespace)
                {
                    THROW_IF_FAILED(m_writer.WriteNodeShallow(&m_reader, FALSE));
                }
                continue;
            }
            const std::wstring name = Name();
            if (isFirst && name != L"svg")
            {
                return false;
            }
            const std::vector<Attribute> attributes = Attributes();
            if (std::exchange(isFirst, false))
            {
                width = WidthOf(attributes);
            }
            const bool isEmpty = m_reader.IsEmptyElement();
            TextLook look = m_looks.empty() ? TextLook{} : m_looks.back();
            Read(attributes, look);
            if (name == L"text" && !isEmpty)
            {
                WriteText(attributes, look);
                continue;
            }
            THROW_IF_FAILED(m_writer.WriteNodeShallow(&m_reader, FALSE));
            if (!isEmpty)
            {
                THROW_HR_IF(E_INVALIDARG, m_looks.size() == MostLevels);
                m_looks.push_back(std::move(look));
            }
        }
        // A damaged file is an expected failure.
        return SUCCEEDED(result) && !isFirst && SUCCEEDED(m_writer.WriteEndDocument()) &&
               SUCCEEDED(m_writer.Flush());
    }

private:
    [[nodiscard]] std::wstring Name() const
    {
        const wchar_t* name = nullptr;
        THROW_IF_FAILED(m_reader.GetLocalName(&name, nullptr));
        return name;
    }

    [[nodiscard]] std::vector<Attribute> Attributes() const
    {
        std::vector<Attribute> attributes;
        for (HRESULT result = m_reader.MoveToFirstAttribute(); result == S_OK;
             result = m_reader.MoveToNextAttribute())
        {
            const wchar_t* prefix = nullptr;
            const wchar_t* space = nullptr;
            const wchar_t* value = nullptr;
            THROW_IF_FAILED(m_reader.GetPrefix(&prefix, nullptr));
            THROW_IF_FAILED(m_reader.GetNamespaceUri(&space, nullptr));
            THROW_IF_FAILED(m_reader.GetValue(&value, nullptr));
            attributes.push_back({prefix, Name(), space, value});
        }
        THROW_IF_FAILED(m_reader.MoveToElement());
        return attributes;
    }

    static double WidthOf(const std::vector<Attribute>& attributes)
    {
        if (const auto width = NumberOf(attributes, L"width"))
        {
            return *width;
        }
        const auto box = std::ranges::find(attributes, L"viewBox", &Attribute::name);
        if (box == attributes.end())
        {
            return 0;
        }
        std::wstring numbers = box->value;
        std::ranges::replace(numbers, L',', L' ');
        double left = 0;
        double top = 0;
        double width = 0;
        return swscanf_s(numbers.c_str(), L"%lf %lf %lf", &left, &top, &width) == 3 ? width : 0;
    }

    // Reads up to the end of the text. A part of it can have a place of its own.
    void WriteText(const std::vector<Attribute>& attributes, TextLook look)
    {
        TextPlace place{.x = NumberOf(attributes, L"x").value_or(0) + NumberOf(attributes, L"dx").value_or(0),
                        .y = NumberOf(attributes, L"y").value_or(0) + NumberOf(attributes, L"dy").value_or(0),
                        .length = NumberOf(attributes, L"textLength")};
        std::string outline;
        const auto write = [&](std::wstring_view text) {
            const TextOutline part =
                OutlineText({.families = look.families, .size = look.size, .isBold = look.isBold}, text,
                            look.anchor, place);
            outline += part.path;
            place.x = part.end;
            place.length.reset();
        };
        XmlNodeType type{};
        for (int depth = 1; depth > 0;)
        {
            const HRESULT result = m_reader.Read(&type);
            THROW_IF_FAILED(result);
            THROW_HR_IF(E_INVALIDARG, result != S_OK);
            if (type == XmlNodeType_EndElement)
            {
                --depth;
            }
            else if (type == XmlNodeType_Element)
            {
                const std::vector<Attribute> inner = Attributes();
                Read(inner, look);
                place.x = NumberOf(inner, L"x").value_or(place.x) + NumberOf(inner, L"dx").value_or(0);
                place.y = NumberOf(inner, L"y").value_or(place.y) + NumberOf(inner, L"dy").value_or(0);
                place.length = NumberOf(inner, L"textLength");
                depth += m_reader.IsEmptyElement() ? 0 : 1;
            }
            else if (type == XmlNodeType_Text || type == XmlNodeType_CDATA)
            {
                const wchar_t* value = nullptr;
                THROW_IF_FAILED(m_reader.GetValue(&value, nullptr));
                write(value);
            }
        }
        THROW_IF_FAILED(m_writer.WriteStartElement(nullptr, L"path", L"http://www.w3.org/2000/svg"));
        for (const Attribute& attribute : attributes)
        {
            if (!BelongsToText(attribute) && attribute.prefix.empty())
            {
                THROW_IF_FAILED(m_writer.WriteAttributeString(nullptr, attribute.name.c_str(), nullptr,
                                                              attribute.value.c_str()));
            }
        }
        const auto path = slipway::FromUtf8(outline).value();
        THROW_IF_FAILED(m_writer.WriteAttributeString(nullptr, L"d", nullptr, path.c_str()));
        THROW_IF_FAILED(m_writer.WriteEndElement());
    }

    IXmlReader& m_reader;
    IXmlWriter& m_writer;
    std::vector<TextLook> m_looks;
};

std::string ReadAll(IStream& stream)
{
    STATSTG state{};
    THROW_IF_FAILED(stream.Stat(&state, STATFLAG_NONAME));
    std::string content(static_cast<size_t>(state.cbSize.QuadPart), '\0');
    THROW_IF_FAILED(IStream_Reset(&stream));
    THROW_IF_FAILED(IStream_Read(&stream, content.data(), static_cast<ULONG>(content.size())));
    return content;
}

} // namespace

std::optional<SvgDrawing> PrepareSvg(std::string_view svg)
{
    if (svg.empty())
    {
        return std::nullopt;
    }
    const auto toStream = [](std::string_view content) {
        wil::com_ptr<IStream> stream;
        stream.attach(
            SHCreateMemStream(content.empty() ? nullptr : reinterpret_cast<const BYTE*>(content.data()),
                              static_cast<UINT>(content.size())));
        THROW_IF_NULL_ALLOC(stream);
        return stream;
    };
    const auto input = toStream(svg);
    const auto output = toStream({});
    wil::com_ptr<IXmlReader> reader;
    wil::com_ptr<IXmlWriter> writer;
    THROW_IF_FAILED(CreateXmlReader(IID_PPV_ARGS(&reader), nullptr));
    THROW_IF_FAILED(CreateXmlWriter(IID_PPV_ARGS(&writer), nullptr));
    // Many programs write a document type. Without a resolver, nothing outside of the file is read.
    THROW_IF_FAILED(reader->SetProperty(XmlReaderProperty_DtdProcessing, DtdProcessing_Parse));
    THROW_IF_FAILED(reader->SetProperty(XmlReaderProperty_XmlResolver, 0));
    THROW_IF_FAILED(reader->SetInput(input.get()));
    THROW_IF_FAILED(writer->SetProperty(XmlWriterProperty_OmitXmlDeclaration, TRUE));
    THROW_IF_FAILED(writer->SetOutput(output.get()));
    SvgDrawing drawing;
    if (!Converter{*reader.get(), *writer.get()}.Run(drawing.width))
    {
        return std::nullopt;
    }
    // Without its connections, the writer would still hold back a part.
    THROW_IF_FAILED(writer->SetOutput(nullptr));
    drawing.svg = ReadAll(*output.get());
    return drawing;
}

} // namespace tystie
