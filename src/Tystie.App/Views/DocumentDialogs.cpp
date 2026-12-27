#include "pch.h"
#include "Views/DocumentDialogs.h"

#include "Documents/EncodingNames.h"
#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/UnsavedChanges.h"

namespace tystie
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;
using namespace winrt::Microsoft::Windows::Storage::Pickers;

namespace
{

struct Choice
{
    const wchar_t* name;
    std::function<void()> run;
};

// A question with one or two answers, and always the possibility to cancel.
void Ask(FrameworkElement const& owner, const wchar_t* title, const std::wstring& text, Choice first,
         std::optional<Choice> second, std::function<void()> closed, slipway::DialogQueue& dialogs)
{
    const ContentDialog dialog =
        slipway::BuildDialog(owner, title, slipway::CreateText(text, L"FormTextStyle"));
    dialog.PrimaryButtonText(first.name);
    dialog.SecondaryButtonText(second ? second->name : L"");
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    // Enter must not discard anything by accident.
    dialog.DefaultButton(ContentDialogButton::Close);
    dialogs.Show(dialog, [first = std::move(first), second = std::move(second),
                          closed = std::move(closed)](ContentDialogResult chosen) {
        closed();
        if (chosen == ContentDialogResult::Primary)
        {
            first.run();
        }
        else if (chosen == ContentDialogResult::Secondary)
        {
            second->run();
        }
    });
}

winrt::fire_and_forget ChooseSavePath(winrt::Microsoft::UI::WindowId window, std::wstring path,
                                      std::wstring name, std::function<void(std::wstring)> chosen,
                                      slipway::ErrorReporter& errors)
{
    try
    {
        const FileSavePicker picker{window};
        const std::filesystem::path suggested{name};
        const std::wstring ending = suggested.has_extension() ? suggested.extension().wstring() : L".txt";
        picker.FileTypeChoices().Insert(
            ending, winrt::single_threaded_vector<winrt::hstring>({winrt::hstring{ending}}));
        picker.FileTypeChoices().Insert(L"*.*", winrt::single_threaded_vector<winrt::hstring>({L"."}));
        picker.SuggestedFileName(suggested.wstring());
        if (!path.empty())
        {
            picker.SuggestedFolder(std::filesystem::path{path}.parent_path().wstring());
        }
        if (const PickFileResult result = co_await picker.PickSaveFileAsync())
        {
            chosen(std::wstring{result.Path()});
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(L"Choice of a file");
    }
}

} // namespace

DocumentQuestions CreateDocumentQuestions(FrameworkElement const& owner, slipway::DialogQueue& dialogs,
                                          slipway::ErrorReporter& errors)
{
    const auto weakOwner = winrt::make_weak(owner);
    // A question for a window that is gone has no answer.
    const auto ask = [weakOwner, &dialogs](const wchar_t* title, const std::wstring& text, Choice first,
                                           std::optional<Choice> second, std::function<void()> closed) {
        if (const auto window = weakOwner.get())
        {
            Ask(window, title, text, std::move(first), std::move(second), std::move(closed), dialogs);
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
    questions.changedOutside = [ask](const Document& document, auto keep, auto reload, auto closed) {
        const Texts& texts = CurrentTexts();
        ask(texts.changedOutside(), texts.changedWhileEditing(document.name),
            {texts.keepMine(), std::move(keep)}, Choice{texts.reload(), std::move(reload)},
            std::move(closed));
    };
    questions.overwrite = [ask](const Document& document, auto overwrite) {
        const Texts& texts = CurrentTexts();
        ask(texts.changedOutside(), texts.changedBeforeSaving(document.name),
            {texts.overwrite(), std::move(overwrite)}, std::nullopt, [] {});
    };
    questions.characterLost = [ask](const Document& document, const std::wstring& character, size_t line,
                                    auto saveAsUtf8) {
        const Texts& texts = CurrentTexts();
        ask(texts.someLost(), texts.characterLost(character, line, NameOf(document.encoding)),
            {texts.saveAsUtf8(), std::move(saveAsUtf8)}, std::nullopt, [] {});
    };
    questions.reopen = [ask](const Document&, auto discard) {
        const Texts& texts = CurrentTexts();
        ask(texts.reopenAs(), texts.discardForReopening(),
            {slipway::CurrentTexts().doNotSave(), std::move(discard)}, std::nullopt, [] {});
    };
    questions.savePath = [weakOwner, &errors](const Document& document, auto chosen) {
        if (const auto window = weakOwner.get())
        {
            ChooseSavePath(window.XamlRoot().ContentIslandEnvironment().AppWindowId(), document.path,
                           document.name, std::move(chosen), errors);
        }
    };
    return questions;
}

winrt::fire_and_forget ChooseFiles(winrt::Microsoft::UI::WindowId window,
                                   std::function<void(std::vector<std::wstring>)> chosen,
                                   slipway::ErrorReporter& errors)
{
    try
    {
        const FileOpenPicker picker{window};
        picker.FileTypeFilter().Append(L"*");
        const auto results = co_await picker.PickMultipleFilesAsync();
        std::vector<std::wstring> paths;
        for (const PickFileResult& result : results)
        {
            paths.emplace_back(result.Path());
        }
        if (!paths.empty())
        {
            chosen(std::move(paths));
        }
    }
    catch (...)
    {
        errors.ReportCurrentException(L"Choice of a file");
    }
}

void AskForLine(FrameworkElement const& owner, const CaretPlace& caret, std::function<void(size_t)> chosen,
                slipway::DialogQueue& dialogs, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const StackPanel panel;
    const TextBox field = slipway::AddField(panel, texts.lineNumber(), std::to_wstring(caret.line));
    const ContentDialog dialog = slipway::BuildDialog(owner, texts.goToLine(), panel);
    dialog.PrimaryButtonText(texts.goToLine());
    dialog.CloseButtonText(slipway::CurrentTexts().cancel());
    field.Loaded([](auto const& sender, auto&&) { sender.template as<TextBox>().SelectAll(); });
    const auto line = std::make_shared<size_t>();
    slipway::ShowForm(
        dialog,
        [field, line] {
            // Longer numbers than any file has lines are not needed.
            constexpr size_t MostDigits = 10;
            const std::wstring text{field.Text()};
            if (text.empty() || text.size() > MostDigits ||
                text.find_first_not_of(L"0123456789") != text.npos)
            {
                return false;
            }
            *line = std::max<size_t>(std::stoull(text), 1);
            return true;
        },
        [line, chosen = std::move(chosen)] { chosen(*line); }, dialogs, errors);
}

} // namespace tystie
