#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Norwegian{
    .menu = L"Meny",
    .newFile = L"Ny fil",
    .open = L"Åpne",
    .recentFiles = L"Nylig brukt",
    .saveAs = L"Lagre som",
    .undo = L"Angre",
    .redo = L"Gjør om",
    .cut = L"Klipp ut",
    .copy = L"Kopier",
    .paste = L"Lim inn",
    .remove = L"Slett",
    .selectAll = L"Merk alt",
    .goToLine = L"Gå til linje",
    .nextTab = L"Neste fane",
    .previousTab = L"Forrige fane",
    .untitled = L"Uten navn {0}",
    .editor = L"Tekst",
    .place = L"Linje {0}, kolonne {1}",
    .selected = L"{0} merket",
    .lineNumber = L"Linjenummer",
    .encoding = L"Tegnkoding",
    .lineEndings = L"Linjeslutt",
    .mixed = L"{0}, blandet",
    .reopenAs = L"Åpne på nytt som",
    .convertTo = L"Konverter til",
    .opening = L"Åpner {0}",
    .notOpened = L"{0} kunne ikke åpnes.",
    .notSaved = L"{0} kunne ikke lagres.",
    .tooLarge = L"Filer over 1 GB støttes ikke.",
    .notReadable = L"Filen kan ikke leses som {0} uten å endres.",
    .someLost = L"Tegn ville gått tapt",
    .characterLost = L"Tegnet «{0}» på linje {1} finnes ikke i {2}. Ingenting er lagret ennå.",
    .saveAsUtf8 = L"Lagre som UTF-8",
    .oldFileRemains = L"Den forrige versjonen ligger fortsatt her: {0}",
    .changedOutside = L"Filen er endret",
    .changedWhileEditing = L"Et annet program har endret {0}, og teksten din har ulagrede endringer.",
    .keepMine = L"Behold teksten min",
    .reload = L"Last inn på nytt",
    .reloaded = L"{0} ble endret av et annet program og er lastet inn på nytt.",
    .gone = L"{0} finnes ikke lenger. Teksten er fortsatt åpen her.",
    .changedBeforeSaving =
        L"Et annet program har endret {0} siden den ble åpnet. Hvis du skriver over, går de endringene tapt.",
    .overwrite = L"Skriv over",
    .discardForReopening = L"De ulagrede endringene går tapt hvis filen leses på nytt.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
