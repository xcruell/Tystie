#include "pch.h"
#include "Views/MarkdownElements.h"

#include "Language/Texts.h"
#include "Markdown/LinkTarget.h"
#include "Slipway.Core/Platform/Utf8.h"
#include "Slipway/Commands/ClipboardText.h"
#include "Slipway/Commands/PressedKeys.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/PictureBitmap.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::UI::Xaml::Documents;
using slipway::ThemeResource;
using ElementStyle = winrt::Microsoft::UI::Xaml::Style;
using winrt::Windows::UI::Text::FontStyle;
using winrt::Windows::UI::Text::TextDecorations;

namespace
{

constexpr const wchar_t* ErrorContext = L"Preview";
// Longer code is shown without colors, which would need too many elements.
constexpr size_t LongestColoredCode = 50 * 1024;

template <typename Target> void ApplyStyle(Target const& element, const wchar_t* style)
{
    element.Style(ThemeResource<ElementStyle>(style));
}

Run CreateRun(const MarkdownSpan& span)
{
    const Run run;
    run.Text(span.text);
    if (span.isBold)
    {
        run.FontWeight(winrt::Microsoft::UI::Text::FontWeights::SemiBold());
    }
    if (span.isItalic)
    {
        run.FontStyle(FontStyle::Italic);
    }
    if (span.isStruckOut)
    {
        run.TextDecorations(TextDecorations::Strikethrough);
    }
    if (span.kind == MarkdownSpan::Kind::Code)
    {
        run.FontFamily(ThemeResource<Media::FontFamily>(L"CodeFont"));
    }
    return run;
}

// Whether something would happen after a click.
bool CanFollow(const std::wstring& link, const std::wstring& documentPath)
{
    const LinkTarget target = ReadLink(link, documentPath);
    if (target.kind != LinkTarget::Kind::Web)
    {
        return target.kind != LinkTarget::Kind::Other;
    }
    try
    {
        const winrt::Windows::Foundation::Uri address{target.value};
        return true;
    }
    catch (const winrt::hresult_invalid_argument&)
    {
        return false;
    }
}

// Shows placeholder instead if the content is no image that Windows can read. wanted is the width in the
// document.
winrt::fire_and_forget ShowContent(Image image, std::shared_ptr<const PictureContent> content,
                                   std::optional<unsigned> wanted, winrt::weak_ref<Border> weakHost,
                                   FrameworkElement placeholder, slipway::ErrorReporter& errors)
{
    try
    {
        const auto stream = slipway::StreamOf(content->bytes);
        double width = content->width;
        bool isShown = true;
        if (content->isDrawing)
        {
            const Media::Imaging::SvgImageSource source;
            image.Source(source);
            isShown =
                co_await source.SetSourceAsync(stream) == Media::Imaging::SvgImageSourceLoadStatus::Success;
        }
        else
        {
            const Media::Imaging::BitmapImage source;
            image.Source(source);
            try
            {
                co_await source.SetSourceAsync(stream);
            }
            catch (const winrt::hresult_error&)
            {
                isShown = false;
            }
            width = source.PixelWidth();
        }
        if (wanted)
        {
            width = *wanted;
        }
        // Without a limit it would fill the page.
        if (width > 0)
        {
            image.MaxWidth(width);
        }
        if (const auto host = weakHost.get(); host && !isShown)
        {
            host.Child(placeholder);
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(ErrorContext);
    }
}

// Programs for Windows expect these line endings.
std::wstring WithWindowsLineEndings(std::wstring_view text)
{
    std::wstring result;
    for (const wchar_t character : text)
    {
        if (character == L'\n')
        {
            result += L'\r';
        }
        result += character;
    }
    return result;
}

void NameTask(Primitives::ToggleButton const& mark, bool isDone)
{
    const Texts& texts = CurrentTexts();
    Automation::AutomationProperties::SetName(mark, isDone ? texts.taskDone() : texts.taskOpen());
}

// How a notice of GitHub looks and is called.
struct NoticeLook
{
    slipway::IconName icon;
    const wchar_t* name;
    slipway::ColorValue color;
};

NoticeLook LookOf(MarkdownBlock::Notice notice, const SyntaxPalette& colors)
{
    const Texts& texts = CurrentTexts();
    const auto colorOf = [&colors](SyntaxRole role) {
        const auto color = colors.syntax.find(role);
        return color == colors.syntax.end() ? colors.text : color->second;
    };
    switch (notice)
    {
    case MarkdownBlock::Notice::Note:
        return {Icon::Properties, texts.notice(), colors.link};
    case MarkdownBlock::Notice::Tip:
        return {Icon::Tip, texts.tip(), colorOf(SyntaxRole::String)};
    case MarkdownBlock::Notice::Important:
        return {Icon::Important, texts.important(), colorOf(SyntaxRole::Keyword)};
    case MarkdownBlock::Notice::Warning:
        return {Icon::Warning, texts.warning(), colorOf(SyntaxRole::Warning)};
    case MarkdownBlock::Notice::Caution:
        return {Icon::Caution, texts.caution(), colorOf(SyntaxRole::Error)};
    }
    FAIL_FAST();
}

// Code within a text lies on a plate of its own.
void HighlightCode(RichTextBlock const& text, const std::vector<MarkdownSpan>& spans,
                   const SyntaxPalette& colors)
{
    const TextHighlighter highlighter;
    highlighter.Background(CreateBrush(colors.currentLine));
    highlighter.Foreground(CreateBrush(colors.text));
    int32_t position = 0;
    for (const MarkdownSpan& span : spans)
    {
        const bool hasText = span.kind == MarkdownSpan::Kind::Text || span.kind == MarkdownSpan::Kind::Code;
        const int32_t length = hasText ? static_cast<int32_t>(span.text.size()) : 1;
        if (span.kind == MarkdownSpan::Kind::Code)
        {
            highlighter.Ranges().Append({position, length});
        }
        position += length;
    }
    if (highlighter.Ranges().Size() > 0)
    {
        text.TextHighlighters().Append(highlighter);
    }
}

TextAlignment AlignmentOf(MarkdownBlock::Side side)
{
    switch (side)
    {
    case MarkdownBlock::Side::Left:
        return TextAlignment::Left;
    case MarkdownBlock::Side::Center:
        return TextAlignment::Center;
    case MarkdownBlock::Side::Right:
        return TextAlignment::Right;
    }
    FAIL_FAST();
}

ColumnDefinition CreateColumn(double width, GridUnitType unit)
{
    ColumnDefinition column;
    column.Width({width, unit});
    return column;
}

} // namespace

MarkdownElements::MarkdownElements(XamlRoot const& root, const LanguageCatalog& languages, Actions actions,
                                   PreviewPictures& pictures, slipway::IconProvider& icons,
                                   slipway::ErrorReporter& errors)
    : m_languages{languages}, m_actions{std::move(actions)}, m_pictures{pictures}, m_icons{icons},
      m_errors{errors}, m_code{std::make_unique<EditorView>(root, errors)}
{
}

void MarkdownElements::Paint(const SyntaxPalette& colors)
{
    m_colors = colors;
    m_code->Show(colors);
}

FrameworkElement MarkdownElements::Create(const MarkdownBlock& block,
                                          const PreviewViewModel::Preview& preview) const
{
    using enum MarkdownBlock::Kind;
    switch (block.kind)
    {
    case Paragraph:
        return CreateText(block, L"MarkdownTextStyle", preview);
    case Heading:
        return CreateHeading(block, preview);
    case Quote:
        return CreateQuote(block, preview);
    case List:
        return CreateList(block, preview);
    case Item:
        return CreateAll(block.children, preview);
    case Code:
        return CreateCode(block, preview);
    case Rule: {
        const Border rule;
        ApplyStyle(rule, L"MarkdownRuleStyle");
        return rule;
    }
    case Table:
        return CreateTable(block, preview);
    case Row:
    case Cell:
        break;
    }
    FAIL_FAST();
}

StackPanel MarkdownElements::CreateAll(const std::vector<MarkdownBlock>& blocks,
                                       const PreviewViewModel::Preview& preview) const
{
    const Panel panel;
    ApplyStyle(panel, L"MarkdownBlocksStyle");
    for (const MarkdownBlock& block : blocks)
    {
        panel.Children().Append(Create(block, preview));
    }
    return panel;
}

RichTextBlock MarkdownElements::CreateText(const MarkdownBlock& block, const wchar_t* style,
                                           const PreviewViewModel::Preview& preview) const
{
    const RichTextBlock text;
    ApplyStyle(text, style);
    text.TextAlignment(AlignmentOf(block.side));
    const Documents::Paragraph paragraph;
    for (size_t next = 0; next < block.spans.size();)
    {
        next = AddSpans(paragraph.Inlines(), block.spans, next, preview);
    }
    text.Blocks().Append(paragraph);
    HighlightCode(text, block.spans, m_colors);
    return text;
}

size_t MarkdownElements::AddSpans(Inlines const& inlines, const std::vector<MarkdownSpan>& spans,
                                  size_t first, const PreviewViewModel::Preview& preview) const
{
    const MarkdownSpan& span = spans[first];
    if (span.kind == MarkdownSpan::Kind::LineBreak)
    {
        inlines.Append(LineBreak{});
        return first + 1;
    }
    if (span.kind == MarkdownSpan::Kind::Picture)
    {
        const InlineUIContainer container;
        container.Child(CreatePicture(span, preview));
        inlines.Append(container);
        return first + 1;
    }
    if (span.link.empty() || !CanFollow(span.link, preview.documentPath))
    {
        inlines.Append(CreateRun(span));
        return first + 1;
    }
    const Hyperlink link;
    link.Foreground(CreateBrush(m_colors.link));
    ToolTipService::SetToolTip(link, winrt::box_value(span.link));
    link.Click([this, target = span.link](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { m_actions.followLink(target); });
    });
    size_t next = first;
    for (; next < spans.size() && spans[next].link == span.link &&
           (spans[next].kind == MarkdownSpan::Kind::Text || spans[next].kind == MarkdownSpan::Kind::Code);
         ++next)
    {
        link.Inlines().Append(CreateRun(spans[next]));
    }
    inlines.Append(link);
    return next;
}

FrameworkElement MarkdownElements::CreateList(const MarkdownBlock& list,
                                              const PreviewViewModel::Preview& preview) const
{
    const Grid grid;
    ApplyStyle(grid, L"MarkdownListStyle");
    grid.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Auto));
    grid.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Star));
    for (size_t index = 0; index < list.children.size(); ++index)
    {
        RowDefinition row;
        row.Height({1, GridUnitType::Auto});
        grid.RowDefinitions().Append(row);
        const Element marker = CreateMarker(list, index, preview);
        const Element content = Create(list.children[index], preview);
        Grid::SetColumn(content, 1);
        for (const Element& element : {marker, content})
        {
            Grid::SetRow(element, static_cast<int32_t>(index));
            grid.Children().Append(element);
        }
    }
    return grid;
}

FrameworkElement MarkdownElements::CreateMarker(const MarkdownBlock& list, size_t index,
                                                const PreviewViewModel::Preview& preview) const
{
    if (list.children[index].isDone)
    {
        return CreateTaskMark(list.children[index], L"MarkdownTaskStyle", preview);
    }
    return slipway::CreateText(list.firstNumber ? std::to_wstring(*list.firstNumber + index) + L"."
                                                : std::wstring{L"\u2022"},
                               L"MarkdownMarkerStyle");
}

FrameworkElement MarkdownElements::CreateHeading(const MarkdownBlock& heading,
                                                 const PreviewViewModel::Preview& preview) const
{
    const RichTextBlock text =
        CreateText(heading, std::format(L"MarkdownHeading{}Style", heading.level).c_str(), preview);
    Automation::AutomationProperties::SetHeadingLevel(
        text, static_cast<Automation::Peers::AutomationHeadingLevel>(heading.level));
    if (!heading.isDone)
    {
        return text;
    }
    const Grid row;
    row.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Auto));
    row.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Star));
    row.Children().Append(CreateTaskMark(heading, L"MarkdownHeadingTaskStyle", preview));
    Grid::SetColumn(text, 1);
    row.Children().Append(text);
    return row;
}

FrameworkElement MarkdownElements::CreateTaskMark(const MarkdownBlock& task, const wchar_t* style,
                                                  const PreviewViewModel::Preview& preview) const
{
    const Primitives::ToggleButton mark;
    ApplyStyle(mark, style);
    mark.IsChecked(*task.isDone);
    NameTask(mark, *task.isDone);
    if (!preview.choices.ticksTasks)
    {
        mark.IsHitTestVisible(false);
        mark.IsTabStop(false);
        return mark;
    }
    ToolTipService::SetToolTip(mark, winrt::box_value(CurrentTexts().tickTasks()));
    // Not its click, which assistive technology leaves out.
    const auto toggled = [this, number = task.taskNumber,
                          shown = std::make_shared<bool>(*task.isDone)](auto const& sender, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            const auto changed = sender.template as<Primitives::ToggleButton>();
            const bool isDone = changed.IsChecked().Value();
            if (isDone == *shown)
            {
                return;
            }
            // A click of the mouse without the key can be an accident.
            const bool isAccident = changed.IsPointerOver() && changed.FocusState() == FocusState::Pointer &&
                                    !slipway::IsKeyDown(winrt::Windows::System::VirtualKey::Control);
            if (isAccident || !m_actions.tick(changed, number))
            {
                changed.IsChecked(*shown);
                return;
            }
            *shown = isDone;
            NameTask(changed, isDone);
        });
    };
    mark.Checked(toggled);
    mark.Unchecked(toggled);
    return mark;
}

FrameworkElement MarkdownElements::CreateQuote(const MarkdownBlock& quote,
                                               const PreviewViewModel::Preview& preview) const
{
    const Border border;
    ApplyStyle(border, L"MarkdownQuoteStyle");
    const Panel content = CreateAll(quote.children, preview);
    if (quote.notice)
    {
        const NoticeLook look = LookOf(*quote.notice, m_colors);
        const auto brush = CreateBrush(look.color);
        border.BorderBrush(brush);
        const Panel heading;
        ApplyStyle(heading, L"FindRowStyle");
        const TextBlock name = slipway::CreateText(look.name, L"MarkdownNoticeStyle");
        name.Foreground(brush);
        heading.Children().Append(slipway::CreateIcon(m_icons.Get(look.icon), L"MarkSize"));
        heading.Children().Append(name);
        content.Children().InsertAt(0, heading);
    }
    border.Child(content);
    return border;
}

FrameworkElement MarkdownElements::CreateTable(const MarkdownBlock& table,
                                               const PreviewViewModel::Preview& preview) const
{
    // In characters. Columns share the space by the length of their texts, but usual words stay whole.
    constexpr size_t Widest = 40;
    constexpr size_t LongestWord = 16;
    struct Column
    {
        size_t text{1};
        size_t word{1};
    };
    std::vector<Column> columns;
    const Grid grid;
    ApplyStyle(grid, L"MarkdownTableStyle");
    if (table.side != MarkdownBlock::Side::Left)
    {
        grid.HorizontalAlignment(table.side == MarkdownBlock::Side::Center ? HorizontalAlignment::Center
                                                                           : HorizontalAlignment::Right);
    }
    for (size_t index = 0; index < table.children.size(); ++index)
    {
        RowDefinition row;
        row.Height({1, GridUnitType::Auto});
        grid.RowDefinitions().Append(row);
        const std::vector<MarkdownBlock>& cells = table.children[index].children;
        columns.resize(std::max(columns.size(), cells.size()));
        for (size_t column = 0; column < cells.size(); ++column)
        {
            const MarkdownBlock& cell = cells[column];
            size_t length = 0;
            size_t word = 0;
            for (const MarkdownSpan& span : cell.spans)
            {
                for (const wchar_t character : span.text)
                {
                    word = character == L' ' ? 0 : word + 1;
                    columns[column].word = std::clamp(word, columns[column].word, LongestWord);
                }
                length += span.text.size();
            }
            columns[column].text = std::clamp(length, columns[column].text, Widest);
            const RichTextBlock text = CreateText(
                cell, cell.isInHeader ? L"MarkdownHeaderCellStyle" : L"MarkdownTextStyle", preview);
            const Border border;
            ApplyStyle(border, L"MarkdownCellStyle");
            border.Child(text);
            Grid::SetRow(border, static_cast<int32_t>(index));
            Grid::SetColumn(border, static_cast<int32_t>(column));
            grid.Children().Append(border);
        }
    }
    const auto widthOf = [character = ThemeResource<double>(L"MarkdownCharacterWidth"),
                          space = ThemeResource<double>(L"MarkdownCellSpace")](size_t length) {
        return static_cast<double>(length) * character + space;
    };
    double narrowest = 0;
    double widest = 0;
    for (const Column& column : columns)
    {
        const ColumnDefinition definition = CreateColumn(widthOf(column.text), GridUnitType::Star);
        definition.MinWidth(widthOf(column.word));
        grid.ColumnDefinitions().Append(definition);
        narrowest += widthOf(column.word);
        widest += widthOf(column.text);
    }
    // Too many columns can be scrolled sideways. The wheel stays with the page.
    const ScrollView scroller;
    scroller.ContentOrientation(ScrollingContentOrientation::Both);
    scroller.VerticalScrollMode(ScrollingScrollMode::Disabled);
    scroller.VerticalScrollBarVisibility(ScrollingScrollBarVisibility::Hidden);
    scroller.IgnoredInputKinds(ScrollingInputKinds::MouseWheel);
    scroller.Content(grid);
    scroller.SizeChanged(
        [weakGrid = winrt::make_weak(grid), narrowest, widest](auto&&, SizeChangedEventArgs const& args) {
            if (const auto table = weakGrid.get())
            {
                table.Width(std::clamp<double>(args.NewSize().Width, narrowest, widest));
            }
        });
    return scroller;
}

FrameworkElement MarkdownElements::CreateCode(const MarkdownBlock& code,
                                              const PreviewViewModel::Preview& preview) const
{
    const RichTextBlock text;
    ApplyStyle(text, L"MarkdownCodeStyle");
    const Documents::Paragraph paragraph;
    std::string_view content{code.code};
    if (content.ends_with('\n'))
    {
        content.remove_suffix(1);
    }
    m_code->Language(content.size() <= LongestColoredCode ? m_languages.FindByName(code.language) : nullptr);
    m_code->Text(content);
    for (const EditorView::ColoredPart& part : m_code->ColoredParts())
    {
        const Run run;
        run.Text(slipway::FromUtf8(content.substr(part.range.start, part.range.length)).value());
        run.Foreground(CreateBrush(part.color));
        paragraph.Inlines().Append(run);
    }
    text.Blocks().Append(paragraph);
    const Border plate;
    ApplyStyle(plate, L"MarkdownCodePlateStyle");
    // The colors of the code are made to be readable on this one.
    plate.Background(CreateBrush(m_colors.currentLine));
    if (!preview.choices.showsCopyButtons)
    {
        plate.Child(text);
        return plate;
    }
    const Grid row;
    row.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Star));
    row.ColumnDefinitions().Append(CreateColumn(1, GridUnitType::Auto));
    row.Children().Append(text);
    const Element copy = CreateCopyButton(WithWindowsLineEndings(slipway::FromUtf8(content).value()));
    Grid::SetColumn(copy, 1);
    row.Children().Append(copy);
    plate.Child(row);
    return plate;
}

FrameworkElement MarkdownElements::CreateCopyButton(std::wstring text) const
{
    const Button button;
    ApplyStyle(button, L"MarkdownCopyStyle");
    const Image icon = slipway::CreateIcon(m_icons.Get(Icon::Copy), L"MarkSize");
    button.Content(icon);
    const wchar_t* const name = CurrentTexts().copy();
    ToolTipService::SetToolTip(button, winrt::box_value(name));
    Automation::AutomationProperties::SetName(button, name);
    button.Click([this, icon, text = std::move(text)](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            slipway::CopyText(text);
            icon.Source(m_icons.Get(Icon::Done));
        });
    });
    // The sign that it has worked stays as long as the user is there.
    const auto reset = [this, weakIcon = winrt::make_weak(icon)](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            if (const auto shown = weakIcon.get())
            {
                shown.Source(m_icons.Get(Icon::Copy));
            }
        });
    };
    button.PointerExited(reset);
    button.LostFocus(reset);
    return button;
}

FrameworkElement MarkdownElements::CreatePicture(const MarkdownSpan& picture,
                                                 const PreviewViewModel::Preview& preview) const
{
    const LinkTarget target = ReadLink(picture.source, preview.documentPath);
    const auto file = preview.pictures.find(picture.source);
    const bool isFile = file != preview.pictures.end();
    const Element placeholder = CreatePlaceholder(picture, preview.documentPath);
    if (!isFile && (!preview.choices.loadsPictures || target.kind != LinkTarget::Kind::Web))
    {
        return placeholder;
    }
    const Image image;
    ApplyStyle(image, L"MarkdownPictureStyle");
    Automation::AutomationProperties::SetName(image, picture.text);
    const Element shown = AddLink(picture, image, preview.documentPath);
    const Border host;
    host.Child(placeholder);
    // Loading can end after the preview is gone.
    const auto complete = [weakHost = winrt::make_weak(host), shown, image, placeholder,
                           width = picture.width,
                           &errors = m_errors](std::shared_ptr<const PictureContent> content) {
        const auto border = weakHost.get();
        if (border && content)
        {
            border.Child(shown);
            ShowContent(image, std::move(content), width, border, placeholder, errors);
        }
    };
    if (isFile)
    {
        m_pictures.LoadFile(file->second, complete);
    }
    else
    {
        m_pictures.Load(
            target.value, [weakHost = winrt::make_weak(host)] { return weakHost.get() != nullptr; },
            complete);
    }
    return host;
}

FrameworkElement MarkdownElements::AddLink(const MarkdownSpan& picture, Image const& image,
                                           const std::wstring& documentPath) const
{
    if (picture.link.empty() || !CanFollow(picture.link, documentPath))
    {
        return image;
    }
    const Button button;
    ApplyStyle(button, L"MarkdownPictureLinkStyle");
    button.Content(image);
    ToolTipService::SetToolTip(button, winrt::box_value(picture.link));
    Automation::AutomationProperties::SetName(button, picture.text);
    button.Click([this, target = picture.link](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { m_actions.followLink(target); });
    });
    return button;
}

FrameworkElement MarkdownElements::CreatePlaceholder(const MarkdownSpan& picture,
                                                     const std::wstring& documentPath) const
{
    const Texts& texts = CurrentTexts();
    const bool isOnline = ReadLink(picture.source, documentPath).kind == LinkTarget::Kind::Web;
    const std::wstring reason{isOnline ? texts.pictureFromInternet() : texts.pictureMissing()};
    const Panel content;
    ApplyStyle(content, L"FindRowStyle");
    content.Children().Append(
        slipway::CreateIcon(m_icons.Get(isOnline ? Icon::Picture : Icon::PictureMissing), L"MarkSize"));
    if (!picture.text.empty())
    {
        content.Children().Append(slipway::CreateText(picture.text, L"MarkdownPlaceholderTextStyle"));
    }
    content.Children().Append(slipway::CreateText(picture.source, L"MarkdownPlaceholderAddressStyle"));
    const Button button;
    ApplyStyle(button, L"MarkdownPlaceholderStyle");
    button.Content(content);
    const std::wstring& target = picture.link.empty() ? picture.source : picture.link;
    button.IsEnabled((isOnline || !picture.link.empty()) && CanFollow(target, documentPath));
    button.Click([this, target](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] { m_actions.followLink(target); });
    });
    const std::wstring description = std::format(L"{}\n{}", reason, picture.source);
    ToolTipService::SetToolTip(button, winrt::box_value(description));
    Automation::AutomationProperties::SetName(button, std::format(L"{} {}", picture.text, description));
    return button;
}

} // namespace tystie
