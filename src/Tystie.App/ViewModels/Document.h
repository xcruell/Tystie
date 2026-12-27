#pragma once

#include "Documents/TextFormat.h"
#include "Editor/EditorView.h"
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
    // The state of the file that the text comes from. Empty without a file.
    std::optional<slipway::FileStamp> stamp;
    // The file does not contain the text as it would be saved now, although the text is the same.
    bool isFormatChanged{};
    // While it is read or written.
    bool isBusy{};
    // While the user decides about a change by another program.
    bool isAsking{};

    [[nodiscard]] bool HasUnsavedChanges() const;
    // Nothing would be lost without it.
    [[nodiscard]] bool IsUntouched() const;
};

using DocumentRef = std::shared_ptr<Document>;

} // namespace tystie
