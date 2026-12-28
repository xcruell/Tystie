#include "pch.h"
#include "Views/FollowBar.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using slipway::ThemeResource;
using ElementStyle = winrt::Microsoft::UI::Xaml::Style;

namespace
{

Visibility VisibleIf(bool isVisible)
{
    return isVisible ? Visibility::Visible : Visibility::Collapsed;
}

} // namespace

FollowBar::FollowBar(DocumentsViewModel& documents, slipway::IconProvider& icons,
                     slipway::ErrorReporter& errors)
    : m_documents{documents}, m_errors{errors}
{
    const Texts& texts = CurrentTexts();
    m_bar.Style(ThemeResource<ElementStyle>(L"FollowBarStyle"));
    m_bar.Children().Append(slipway::CreateIcon(icons.Get(Icon::FollowLog), L"ToolbarIconSize"));
    m_text = slipway::CreateText({}, L"FollowTextStyle");
    m_bar.Children().Append(m_text);
    m_follow = AddButton(texts.followLive(), [this] { m_documents.Follow(true); });
    m_decline = AddButton(slipway::CurrentTexts().close(), [this] { m_documents.DeclineFollowing(); });
    m_toEnd = AddButton(texts.jumpToEnd(), [this] { m_documents.Active().editor->ScrollToEnd(); });
    m_stop = AddButton(texts.stopFollowing(), [this] { m_documents.Follow(false); });
    Update();
}

FrameworkElement FollowBar::Element() const
{
    return m_bar;
}

FollowBar::Button FollowBar::AddButton(const wchar_t* name, std::function<void()> click)
{
    const Button button;
    button.Style(ThemeResource<ElementStyle>(L"DialogButtonStyle"));
    button.Content(winrt::box_value(name));
    button.Click([&errors = m_errors, click = std::move(click)](auto&&, auto&&) {
        errors.Guard(L"Following a log", click);
    });
    m_bar.Children().Append(button);
    return button;
}

void FollowBar::Update() const
{
    const Document& document = m_documents.Active();
    const bool isLog = document.language && document.language->lexer == OwnLogLexer;
    const bool isOffered = isLog && !document.isFollowingDeclined && document.CanBeFollowed();
    m_bar.Visibility(VisibleIf(document.isFollowed || isOffered));
    if (!document.isFollowed && !isOffered)
    {
        return;
    }
    const Texts& texts = CurrentTexts();
    m_text.Text(document.isFollowed ? texts.following() : texts.offerFollowing());
    m_follow.Visibility(VisibleIf(isOffered));
    m_decline.Visibility(VisibleIf(isOffered));
    m_toEnd.Visibility(VisibleIf(document.isFollowed && !document.editor->IsAtEnd()));
    m_stop.Visibility(VisibleIf(document.isFollowed));
}

} // namespace tystie
