#include "pch.h"
#include "Views/DocumentDialogs.h"

#include "Documents/EncodingNames.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/NumberField.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/UnsavedChanges.h"
#include "Slipway/Themes/ThemeResource.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

struct Choice
{
    const wchar_t* name;
    std::function<void()> run;
};

// A question with one answer, and always the possibility to cancel.
void Ask(FrameworkElement const& owner, const wchar_t* title, const std::wstring& text, Choice choice,
         slipway::DialogQueue& dialogs)
{
    const ContentDialog dialog =
        slipway::BuildDialog(owner, title, slipway::CreateText(text, L"FormTextStyle"));
    dialog.PrimaryButtonText(choice.name);
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    slipway::StartAtCloseButton(dialog);
    dialogs.Show(dialog, [run = std::move(choice.run)](ContentDialogResult chosen) {
        if (chosen == ContentDialogResult::Primary)
        {
            run();
        }
    });
}

struct ChangeAnswers
{
    std::function<void()> keep;
    std::function<void()> reload;
    std::function<void()> compare;
    std::function<void()> closed;
};

// Comparing also closes the question. The file is not replaced without another one.
void AskAboutChange(FrameworkElement const& owner, const std::wstring& name, ChangeAnswers answers,
                    slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const StackPanel content;
    content.Children().Append(slipway::CreateText(texts.changedWhileEditing(name), L"FormTextStyle"));
    const Button compare;
    compare.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"DialogButtonStyle"));
    compare.Content(winrt::box_value(texts.compare()));
    compare.Margin(slipway::ThemeResource<Thickness>(L"CompareButtonMargin"));
    content.Children().Append(compare);
    const ContentDialog dialog = slipway::BuildDialog(owner, texts.changedOutside(), content);
    dialog.PrimaryButtonText(texts.keepMine());
    dialog.SecondaryButtonText(texts.reload());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    slipway::StartAtCloseButton(dialog);
    const auto isComparing = std::make_shared<bool>();
    compare.Click([weakDialog = winrt::make_weak(dialog), isComparing, &errors](auto&&, auto&&) {
        errors.Guard(L"Question about a change", [&] {
            *isComparing = true;
            if (const auto open = weakDialog.get())
            {
                open.Hide();
            }
        });
    });
    dialogs.Show(dialog, [answers = std::move(answers), isComparing](ContentDialogResult chosen) {
        answers.closed();
        if (*isComparing)
        {
            answers.compare();
        }
        else if (chosen == ContentDialogResult::Primary)
        {
            answers.keep();
        }
        else if (chosen == ContentDialogResult::Secondary)
        {
            answers.reload();
        }
    });
}

} // namespace

DocumentQuestions CreateDocumentQuestions(FrameworkElement const& owner, std::function<void()> compare,
                                          const slipway::FileChooser& chooser, slipway::DialogQueue& dialogs,
                                          slipway::ErrorReporter& errors)
{
    const auto weakOwner = winrt::make_weak(owner);
    // A question for a window that is gone has no answer.
    const auto ask = [weakOwner, &dialogs](const wchar_t* title, const std::wstring& text, Choice choice) {
        if (const auto window = weakOwner.get())
        {
            Ask(window, title, text, std::move(choice), dialogs);
        }
    };
    DocumentQuestions questions;
    questions.unsaved = [weakOwner, &dialogs](const Document& document, auto save, auto discard) {
        if (const auto window = weakOwner.get())
        {
            slipway::AskAboutUnsavedChanges(window, document.name, std::move(save), std::move(discard),
                                            dialogs);
        }
    };
    questions.changedOutside = [weakOwner, compare = std::move(compare), &dialogs,
                                &errors](const Document& document, auto keep, auto reload, auto closed) {
        if (const auto window = weakOwner.get())
        {
            AskAboutChange(window, document.name,
                           {std::move(keep), std::move(reload), compare, std::move(closed)}, dialogs, errors);
        }
    };
    questions.overwrite = [ask](const Document& document, auto overwrite) {
        const Texts& texts = CurrentTexts();
        ask(texts.changedOutside(), texts.changedBeforeSaving(document.name),
            {texts.overwrite(), std::move(overwrite)});
    };
    questions.characterLost = [ask](const Document& document, const std::wstring& character, size_t line,
                                    auto saveAsUtf8) {
        const Texts& texts = CurrentTexts();
        ask(texts.someLost(), texts.characterLost(character, line, NameOf(document.encoding)),
            {texts.saveAsUtf8(), std::move(saveAsUtf8)});
    };
    questions.reopen = [ask](const Document&, auto discard) {
        const Texts& texts = CurrentTexts();
        ask(texts.reopenAs(), texts.discardForReopening(),
            {slipway::CurrentTexts().doNotSave(), std::move(discard)});
    };
    questions.savePath = [&chooser](const Document& document, auto chosen) {
        const std::filesystem::path suggested{document.name};
        chooser.ChooseSavePath({.name = suggested.has_extension() ? document.name : document.name + L".txt",
                                .folder = std::filesystem::path{document.path}.parent_path()},
                               std::move(chosen));
    };
    return questions;
}

void AskForLine(FrameworkElement const& owner, const CaretPlace& caret, std::function<void(size_t)> chosen,
                slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel;
    constexpr slipway::NumberRange Lines{1, std::numeric_limits<int>::max()};
    const TextBox field =
        slipway::AddNumberField(panel, texts.lineNumber(), static_cast<int>(caret.line), Lines, errors);
    const ContentDialog dialog = slipway::BuildDialog(owner, texts.goToLine(), panel);
    dialog.PrimaryButtonText(texts.goToLine());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    field.Loaded([](auto const& sender, auto&&) { sender.template as<TextBox>().SelectAll(); });
    const auto line = std::make_shared<size_t>();
    slipway::ShowForm(
        dialog,
        [field, line] {
            const auto number = slipway::ParseWholeNumber(field.Text(), Lines);
            *line = static_cast<size_t>(number.value_or(Lines.least));
            return number.has_value();
        },
        [line, chosen = std::move(chosen)] { chosen(*line); }, dialogs, errors);
}

} // namespace tystie
