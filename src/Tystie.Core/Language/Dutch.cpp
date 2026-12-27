#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Dutch{
    .menu = L"Menu",
    .newFile = L"Nieuw bestand",
    .open = L"Openen",
    .recentFiles = L"Onlangs gebruikt",
    .saveAs = L"Opslaan als",
    .undo = L"Ongedaan maken",
    .redo = L"Opnieuw",
    .cut = L"Knippen",
    .copy = L"Kopiëren",
    .paste = L"Plakken",
    .remove = L"Verwijderen",
    .selectAll = L"Alles selecteren",
    .goToLine = L"Ga naar regel",
    .nextTab = L"Volgend tabblad",
    .previousTab = L"Vorig tabblad",
    .untitled = L"Naamloos {0}",
    .editor = L"Tekst",
    .place = L"Regel {0}, kolom {1}",
    .selected = L"{0} geselecteerd",
    .lineNumber = L"Regelnummer",
    .encoding = L"Codering",
    .lineEndings = L"Regeleinden",
    .mixed = L"{0}, gemengd",
    .reopenAs = L"Opnieuw openen als",
    .convertTo = L"Converteren naar",
    .opening = L"{0} openen",
    .notOpened = L"{0} kon niet worden geopend.",
    .notSaved = L"{0} kon niet worden opgeslagen.",
    .tooLarge = L"Bestanden van meer dan 1 GB worden niet ondersteund.",
    .notReadable = L"Het bestand kan niet als {0} worden gelezen zonder het te wijzigen.",
    .someLost = L"Er zouden tekens verloren gaan",
    .characterLost = L"Het teken ‘{0}’ in regel {1} bestaat niet in {2}. Er is nog niets opgeslagen.",
    .saveAsUtf8 = L"Opslaan als UTF-8",
    .oldFileRemains = L"De vorige versie staat nog hier: {0}",
    .changedOutside = L"Het bestand is gewijzigd",
    .changedWhileEditing =
        L"Een ander programma heeft {0} gewijzigd, en je tekst bevat niet-opgeslagen wijzigingen.",
    .keepMine = L"Mijn tekst behouden",
    .reload = L"Opnieuw laden",
    .reloaded = L"{0} is door een ander programma gewijzigd en opnieuw geladen.",
    .gone = L"{0} bestaat niet meer. De tekst is hier nog geopend.",
    .changedBeforeSaving = L"Een ander programma heeft {0} gewijzigd sinds het is geopend. Bij overschrijven "
                           L"gaan die wijzigingen verloren.",
    .overwrite = L"Overschrijven",
    .discardForReopening =
        L"Je niet-opgeslagen wijzigingen gaan verloren als het bestand opnieuw wordt gelezen.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
