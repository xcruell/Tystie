#pragma once

#include "Slipway.Core/Language/Phrase.h"

namespace tystie
{

using slipway::Phrase;

// Everything Tystie shows to the user, apart from what Slipway brings along. Every language has a file with
// one of these.
struct Texts
{
    // Commands
    Phrase<> menu;
    Phrase<> newFile;
    Phrase<> open;
    Phrase<> recentFiles;
    Phrase<> saveAs;
    Phrase<> undo;
    Phrase<> redo;
    Phrase<> cut;
    Phrase<> copy;
    Phrase<> paste;
    Phrase<> remove;
    Phrase<> selectAll;
    Phrase<> goToLine;
    Phrase<> nextTab;
    Phrase<> previousTab;

    // Editor and status bar
    Phrase<1> untitled;
    Phrase<> editor;
    Phrase<2> place;
    Phrase<1> selected;
    Phrase<> lineNumber;
    Phrase<> encoding;
    Phrase<> lineEndings;
    Phrase<1> mixed;
    Phrase<> reopenAs;
    Phrase<> convertTo;

    // Reading and saving
    Phrase<1> opening;
    Phrase<1> notOpened;
    Phrase<1> notSaved;
    Phrase<> tooLarge;
    Phrase<1> notReadable;
    Phrase<> someLost;
    Phrase<3> characterLost;
    Phrase<> saveAsUtf8;
    Phrase<1> oldFileRemains;

    // Changes by other programs
    Phrase<> changedOutside;
    Phrase<1> changedWhileEditing;
    Phrase<> keepMine;
    Phrase<> reload;
    Phrase<1> reloaded;
    Phrase<1> gone;
    Phrase<1> changedBeforeSaving;
    Phrase<> overwrite;
    Phrase<> discardForReopening;

    // Settings
    Phrase<> credits;
};

extern const Texts English;
extern const Texts German;
extern const Texts Spanish;
extern const Texts French;
extern const Texts Italian;
extern const Texts Portuguese;
extern const Texts Russian;
extern const Texts Chinese;
extern const Texts Japanese;
extern const Texts Korean;
extern const Texts Polish;
extern const Texts Dutch;
extern const Texts Turkish;
extern const Texts Ukrainian;
extern const Texts Swedish;
extern const Texts Czech;
extern const Texts Norwegian;
extern const Texts Finnish;
extern const Texts Romanian;
extern const Texts Indonesian;
extern const Texts Vietnamese;
extern const Texts Hungarian;

// In the language that Slipway has applied.
[[nodiscard]] const Texts& CurrentTexts() noexcept;

} // namespace tystie
