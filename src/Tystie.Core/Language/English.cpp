#include "Language/Texts.h"

namespace tystie
{

constexpr Texts English{
    .menu = L"Menu",
    .newFile = L"New file",
    .open = L"Open",
    .recentFiles = L"Recently used",
    .saveAs = L"Save as",
    .undo = L"Undo",
    .redo = L"Redo",
    .cut = L"Cut",
    .copy = L"Copy",
    .paste = L"Paste",
    .remove = L"Delete",
    .selectAll = L"Select all",
    .goToLine = L"Go to line",
    .nextTab = L"Next tab",
    .previousTab = L"Previous tab",
    .untitled = L"Untitled {0}",
    .editor = L"Text",
    .place = L"Line {0}, column {1}",
    .selected = L"{0} selected",
    .lineNumber = L"Line number",
    .encoding = L"Encoding",
    .lineEndings = L"Line endings",
    .mixed = L"{0}, mixed",
    .reopenAs = L"Reopen as",
    .convertTo = L"Convert to",
    .opening = L"Opening {0}",
    .notOpened = L"{0} could not be opened.",
    .notSaved = L"{0} could not be saved.",
    .tooLarge = L"Files of more than 1 GB are not supported.",
    .notReadable = L"The file cannot be read as {0} without changing it.",
    .someLost = L"Characters would be lost",
    .characterLost = L"The character “{0}” in line {1} does not exist in {2}. Nothing has been saved yet.",
    .saveAsUtf8 = L"Save as UTF-8",
    .oldFileRemains = L"The previous version is still there: {0}",
    .changedOutside = L"The file has changed",
    .changedWhileEditing = L"Another program has changed {0}, and your text has unsaved changes.",
    .keepMine = L"Keep my text",
    .reload = L"Load from disk",
    .reloaded = L"{0} was changed by another program and has been loaded again.",
    .gone = L"{0} no longer exists. The text is still open here.",
    .changedBeforeSaving =
        L"Another program has changed {0} since it was opened. Overwriting replaces those changes.",
    .overwrite = L"Overwrite",
    .discardForReopening = L"Your unsaved changes will be lost if the file is read again.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
