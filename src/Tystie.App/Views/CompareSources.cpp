#include "pch.h"
#include "Views/CompareSources.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway/Composition/UiThread.h"
#include "Themes/Icons.h"

namespace tystie
{

namespace
{

slipway::Command CreateEntry(std::wstring name, std::function<void()> execute)
{
    return {.name = std::move(name),
            .canExecute = [] { return true; },
            .execute = std::move(execute),
            .isChecked = [] { return false; }};
}

} // namespace

CompareSources::CompareSources(DocumentsViewModel& documents, CompareViewModel& compare,
                               slipway::FileChooser& chooser,
                               winrt::Microsoft::UI::Dispatching::DispatcherQueue dispatcher,
                               std::function<void()> show, slipway::ErrorReporter& errors)
    : m_parts{documents, compare, chooser, std::move(dispatcher), std::move(show), errors}
{
}

void CompareSources::AddTo(slipway::CommandMenu& menu) const
{
    const Texts& texts = CurrentTexts();
    const auto& documents = m_parts.documents.All();
    std::vector<slipway::Command> files;
    if (!documents.Active()->path.empty())
    {
        files.push_back(CreateEntry(texts.savedState(), [parts = m_parts] { CompareWithSaved(parts); }));
    }
    files.push_back(CreateEntry(texts.chooseFile(), [parts = m_parts] { CompareWithFile(parts); }));
    std::vector<slipway::Command> tabs;
    for (const DocumentRef& document : documents.All())
    {
        // A tab that was never looked at has no text yet.
        if (document == documents.Active() || document->waitingPlace)
        {
            continue;
        }
        tabs.push_back(CreateEntry(document->name, [parts = m_parts, weak = std::weak_ptr{document}] {
            if (const auto other = weak.lock())
            {
                parts.compare.Compare(CompareViewModel::SourceOf(*other),
                                      CompareViewModel::SourceOf(parts.documents.Active()));
                parts.show();
            }
        }));
    }
    menu.AddOptions(texts.compareWith(), Icon::Compare, {files, tabs});
}

void CompareSources::CompareWithSaved() const
{
    CompareWithSaved(m_parts);
}

void CompareSources::CompareWithSaved(const Parts& parts)
{
    const Document& document = parts.documents.Active();
    if (!document.path.empty())
    {
        parts.compare.CompareWithFile(
            document.path, std::format(L"{} ({})", document.name, CurrentTexts().savedState()),
            document.encoding.codePage, CompareViewModel::SourceOf(document), parts.show);
    }
}

void CompareSources::CompareWithFile(const Parts& parts)
{
    parts.chooser.Choose(slipway::ChoiceKind::AnyFile, [parts](const std::wstring& path) {
        slipway::PostToUiThread(parts.dispatcher, [parts, path] {
            parts.errors.Guard(L"Comparison", [&] {
                parts.compare.CompareWithFile(path, slipway::NameIn(path), std::nullopt,
                                              CompareViewModel::SourceOf(parts.documents.Active()),
                                              parts.show);
            });
        });
    });
}

} // namespace tystie
