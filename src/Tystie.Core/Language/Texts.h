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
    Phrase<> startHint;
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
    Phrase<> newGroup;
    Phrase<> moveToGroup;
    Phrase<> leaveGroup;
    Phrase<> tabLook;
    Phrase<> closeOthers;
    // The name of a program.
    Phrase<1> showIn;
    Phrase<> editGroup;
    Phrase<> collapseGroup;
    Phrase<> expandGroup;
    Phrase<> dissolveGroup;
    Phrase<> closeGroup;
    Phrase<> group;
    Phrase<> groupName;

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
    Phrase<> editorSettings;
    Phrase<> find;
    Phrase<> findNext;
    Phrase<> findPrevious;
    Phrase<> replace;
    Phrase<> replaceWith;
    Phrase<> replaceAll;
    Phrase<> matchCase;
    Phrase<> wholeWords;
    Phrase<> usePattern;
    Phrase<> unclosedGroup;
    Phrase<1> unexpectedParenthesis;
    Phrase<> unclosedSet;
    Phrase<1> nothingToRepeat;
    Phrase<1> invalidPattern;
    Phrase<1> invalidReplacement;
    Phrase<> patternTooExpensive;
    Phrase<> inSelection;
    Phrase<2> matchOf;
    Phrase<> noMatches;
    Phrase<1> replaced;
    Phrase<> findInFolder;
    Phrase<> folder;
    Phrase<> chooseFolder;
    Phrase<> fileTypes;
    Phrase<> fileTypesHint;
    Phrase<> stop;
    Phrase<2> foundInFiles;
    Phrase<1> searchedFiles;
    Phrase<1> notSearched;
    Phrase<> onlyInCloud;
    Phrase<> cutOff;
    Phrase<> folderHint;
    Phrase<1> replaceChosen;
    Phrase<2> replaceQuestion;
    Phrase<1> changedSinceSearch;
    Phrase<1> characterMissing;
    Phrase<> followLive;
    Phrase<> offerFollowing;
    Phrase<> following;
    Phrase<> jumpToEnd;
    Phrase<> stopFollowing;
    Phrase<2> notFollowed;
    Phrase<> compareWith;
    Phrase<> savedState;
    Phrase<> chooseFile;
    Phrase<> compare;
    Phrase<1> differences;
    Phrase<> noDifferences;
    Phrase<> ignoreSpaces;
    Phrase<> ignoreLineEndings;
    Phrase<> nextDifference;
    Phrase<> previousDifference;
    Phrase<> language;
    Phrase<> detectLanguage;
    Phrase<> plainText;
    Phrase<> largeFile;
    Phrase<> view;
    Phrase<> lineNumbers;
    Phrase<> folding;
    Phrase<> matchBraces;
    Phrase<> showWhitespace;
    Phrase<> indentGuides;
    Phrase<> wordWrap;
    Phrase<> colorCodes;
    Phrase<1> changeColor;
    Phrase<> preview;
    Phrase<> textOnly;
    Phrase<> textAndPreview;
    Phrase<> previewOnly;
    Phrase<> copyButtons;
    Phrase<> tickTasks;
    Phrase<> loadPictures;
    Phrase<> loadPicturesHint;
    Phrase<> pictureFromInternet;
    Phrase<> pictureMissing;
    Phrase<> previewTooLarge;
    Phrase<> taskDone;
    Phrase<> taskOpen;
    Phrase<> notice;
    Phrase<> tip;
    Phrase<> important;
    Phrase<> warning;
    Phrase<> caution;
    Phrase<> foldAll;
    Phrase<> unfoldAll;
    Phrase<> zoomIn;
    Phrase<> zoomOut;
    Phrase<> resetZoom;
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
    Phrase<1> sessionNotRestored;
    Phrase<1> backupsDamaged;
    Phrase<1> sessionNotKept;
    Phrase<> recovery;
    Phrase<> recoveryHint;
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
