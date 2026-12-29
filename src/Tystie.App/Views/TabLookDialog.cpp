#include "pch.h"
#include "Views/TabLookDialog.h"

#include "Language/Texts.h"
#include "Composition/UserSettings.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/LookChoices.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

// What the user has chosen so far. Weak references, because the controls own their handlers.
struct Draft
{
    slipway::TabLook look;
    TabLookServices services;
    winrt::weak_ref<Image> image;
    winrt::weak_ref<TextBlock> notice;

    void Show(std::wstring_view message = {}) const
    {
        if (const auto shown = image.get())
        {
            shown.Source(look.image.empty() ? nullptr : IconOf(look, services.images, services.icons));
            shown.Visibility(look.image.empty() ? Visibility::Collapsed : Visibility::Visible);
        }
        if (const auto text = notice.get())
        {
            text.Text(message);
            text.Visibility(message.empty() ? Visibility::Collapsed : Visibility::Visible);
        }
    }
};
using SharedDraft = std::shared_ptr<Draft>;

void ChooseImage(const SharedDraft& draft)
{
    slipway::ChooseOwnImage(draft->services.images, draft->services.chooser, draft->services.errors,
                            [weakDraft = std::weak_ptr{draft}](const slipway::Result<std::wstring>& name) {
                                const auto target = weakDraft.lock();
                                if (!target)
                                {
                                    return;
                                }
                                if (!name.HasValue())
                                {
                                    target->Show(slipway::DescribeImageError(name.Error(), Identity.name));
                                    return;
                                }
                                target->look.image = name.Value();
                                target->Show();
                            });
}

// Appends everything that a look consists of.
SharedDraft AddLookChoices(StackPanel const& content, const slipway::TabLook& look, TabLookServices services)
{
    const slipway::Texts& common = slipway::CurrentTexts();
    const auto image = slipway::CreateIcon(nullptr, L"LookPreviewSize");
    const auto notice = slipway::CreateText({}, L"FormTextStyle");
    const auto draft =
        std::make_shared<Draft>(look, services, winrt::make_weak(image), winrt::make_weak(notice));
    content.Children().Append(slipway::CreateText(common.lookColor(), L"FormHeadingStyle"));
    content.Children().Append(
        slipway::CreateColorChoices(look.color, slipway::CreateText(L"–", L"FormTextStyle"), services.errors,
                                    [draft](std::optional<uint32_t> color) { draft->look.color = color; }));
    content.Children().Append(slipway::CreateText(common.lookSymbol(), L"FormHeadingStyle"));
    content.Children().Append(slipway::CreateSymbolChoices(look.symbol, services.icons, services.errors,
                                                           [draft](const std::wstring& symbol) {
                                                               draft->look.symbol = symbol;
                                                               draft->look.image.clear();
                                                               draft->Show();
                                                           }));
    Button ownImage;
    ownImage.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"DialogButtonStyle"));
    ownImage.Content(winrt::box_value(winrt::hstring{common.ownImage()}));
    ownImage.Click([draft](auto&&, auto&&) {
        draft->services.errors.Guard(L"Image for a tab", [&] { ChooseImage(draft); });
    });
    content.Children().Append(ownImage);
    content.Children().Append(notice);
    content.Children().Append(image);
    draft->Show();
    return draft;
}

StackPanel CreateContent()
{
    StackPanel content;
    content.Spacing(slipway::ThemeResource<double>(L"LookSpacing"));
    return content;
}

void ShowLookDialog(FrameworkElement const& owner, std::wstring_view title, StackPanel const& content,
                    const SharedDraft& draft, std::function<void(const slipway::TabLook&)> chosen)
{
    const slipway::Texts& common = slipway::CurrentTexts();
    const ContentDialog dialog = slipway::BuildDialog(owner, title, content);
    dialog.PrimaryButtonText(common.done());
    dialog.CloseButtonText(common.cancel());
    slipway::ShowForm(
        dialog, [] { return true; }, [draft, chosen = std::move(chosen)] { chosen(draft->look); },
        draft->services.dialogs, draft->services.errors);
}

} // namespace

slipway::IconProvider::ImageSource IconOf(const slipway::TabLook& look, const slipway::IconStore& images,
                                          slipway::IconProvider& icons)
{
    return images.Contains(look.image) ? icons.ForImage(images.PathOf(look.image))
                                       : icons.ForSymbol(look.symbol);
}

void AskForTabLook(FrameworkElement const& owner, const std::wstring& tab, const slipway::TabLook& look,
                   std::function<void(const slipway::TabLook&)> chosen, TabLookServices services)
{
    const StackPanel content = CreateContent();
    const SharedDraft draft = AddLookChoices(content, look, services);
    ShowLookDialog(owner, tab, content, draft, std::move(chosen));
}

void AskForTabGroup(FrameworkElement const& owner, const slipway::TabGroup& group,
                    std::function<void(const slipway::TabGroup&)> chosen, TabLookServices services)
{
    const StackPanel content = CreateContent();
    TextBox name;
    name.Header(winrt::box_value(winrt::hstring{CurrentTexts().groupName()}));
    name.Text(group.name);
    name.SelectAll();
    content.Children().Append(name);
    const SharedDraft draft = AddLookChoices(content, group.look, services);
    ShowLookDialog(owner, CurrentTexts().group(), content, draft,
                   [group, name, chosen = std::move(chosen)](const slipway::TabLook& look) {
                       slipway::TabGroup changed = group;
                       changed.look = look;
                       // Without a name, the group could hardly be recognized.
                       const std::wstring text{name.Text()};
                       changed.name = text.find_first_not_of(L' ') == text.npos ? group.name : text;
                       chosen(changed);
                   });
}

} // namespace tystie
