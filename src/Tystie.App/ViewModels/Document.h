#pragma once

#include "Documents/TextFormat.h"
#include "Editor/EditorView.h"
#include "Slipway.Core/Domain/TabGroups.h"
#include "Slipway.Core/Platform/FileStamp.h"

namespace tystie
{

// What one tab shows.
struct Document
{
    // Empty until the text has been saved for the first time.
    std::wstring path;
    // The name of the file, or a made-up one.
    std::wstring name;
    std::unique_ptr<EditorView> editor;
    TextEncoding encoding;
    LineEnding lineEnding{LineEnding::Windows};
    // Until the user converts them.
    bool hasMixedLineEndings{};
    // Null for plain text.
    const LanguageDefinition* language{};
    // By the user. Empty if it is recognized.
    std::wstring chosenLanguage;
    // The state of the file that the text comes from. Empty without a file.
    std::optional<slipway::FileStamp> stamp;
    // The file does not contain the text as it would be saved now, although the text is the same.
    bool isFormatChanged{};
    // Restored but not read yet. That happens when the user looks at it for the first time.
    std::optional<ViewPlace> waitingPlace;
    // The last backup of the text, see SessionStore, and the version of the text in it.
    std::wstring backup;
    uint64_t backupVersion{};
    // Shows live what other programs add to the file, and nothing else.
    bool isFollowed{};
    // The user does not want to be asked about that any more.
    bool isFollowingDeclined{};
    // Of its tab.
    slipway::TabLook look;
    int group{slipway::TabGroup::None};
    // While it is read or written.
    bool isBusy{};
    // While the user decides about a change by another program.
    bool isAsking{};

    [[nodiscard]] bool HasUnsavedChanges() const;
    // There is a file, and its content is the text.
    [[nodiscard]] bool CanBeFollowed() const;
    // Nothing would be lost without it.
    [[nodiscard]] bool IsUntouched() const;
};

using DocumentRef = std::shared_ptr<Document>;

} // namespace tystie
