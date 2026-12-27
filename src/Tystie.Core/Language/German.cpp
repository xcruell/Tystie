#include "Language/Texts.h"

namespace tystie
{

constexpr Texts German{
    .menu = L"Menü",
    .newFile = L"Neue Datei",
    .open = L"Öffnen",
    .recentFiles = L"Zuletzt verwendet",
    .saveAs = L"Speichern unter",
    .undo = L"Rückgängig",
    .redo = L"Wiederholen",
    .cut = L"Ausschneiden",
    .copy = L"Kopieren",
    .paste = L"Einfügen",
    .remove = L"Löschen",
    .selectAll = L"Alles auswählen",
    .goToLine = L"Gehe zu Zeile",
    .nextTab = L"Nächster Tab",
    .previousTab = L"Vorheriger Tab",
    .untitled = L"Unbenannt {0}",
    .editor = L"Text",
    .place = L"Zeile {0}, Spalte {1}",
    .selected = L"{0} ausgewählt",
    .lineNumber = L"Zeilennummer",
    .encoding = L"Zeichenkodierung",
    .lineEndings = L"Zeilenenden",
    .mixed = L"{0}, gemischt",
    .reopenAs = L"Neu öffnen als",
    .convertTo = L"Umwandeln in",
    .opening = L"{0} wird geöffnet",
    .notOpened = L"{0} konnte nicht geöffnet werden.",
    .notSaved = L"{0} konnte nicht gespeichert werden.",
    .tooLarge = L"Dateien über 1 GB werden nicht unterstützt.",
    .notReadable = L"Die Datei lässt sich nicht als {0} lesen, ohne sie zu verändern.",
    .someLost = L"Zeichen würden verloren gehen",
    .characterLost =
        L"Das Zeichen „{0}“ in Zeile {1} gibt es in {2} nicht. Es wurde noch nichts gespeichert.",
    .saveAsUtf8 = L"Als UTF-8 speichern",
    .oldFileRemains = L"Die vorherige Fassung liegt noch hier: {0}",
    .changedOutside = L"Die Datei wurde geändert",
    .changedWhileEditing =
        L"Ein anderes Programm hat {0} geändert, und dein Text hat ungespeicherte Änderungen.",
    .keepMine = L"Meinen Text behalten",
    .reload = L"Neu laden",
    .reloaded = L"{0} wurde von einem anderen Programm geändert und neu geladen.",
    .gone = L"{0} gibt es nicht mehr. Der Text ist hier noch offen.",
    .changedBeforeSaving = L"Ein anderes Programm hat {0} seit dem Öffnen geändert. Beim Überschreiben gehen "
                           L"diese Änderungen verloren.",
    .overwrite = L"Überschreiben",
    .discardForReopening =
        L"Deine ungespeicherten Änderungen gehen verloren, wenn die Datei neu gelesen wird.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
