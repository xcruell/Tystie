#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Romanian{
    .menu = L"Meniu",
    .newFile = L"Fișier nou",
    .open = L"Deschide",
    .recentFiles = L"Folosite recent",
    .saveAs = L"Salvează ca",
    .undo = L"Anulează",
    .redo = L"Refă",
    .cut = L"Decupează",
    .copy = L"Copiază",
    .paste = L"Lipește",
    .remove = L"Șterge",
    .selectAll = L"Selectează tot",
    .goToLine = L"Mergi la linia",
    .nextTab = L"Fila următoare",
    .previousTab = L"Fila anterioară",
    .untitled = L"Fără titlu {0}",
    .editor = L"Text",
    .place = L"Linia {0}, coloana {1}",
    .selected = L"{0} selectate",
    .lineNumber = L"Numărul liniei",
    .encoding = L"Codificare",
    .lineEndings = L"Sfârșituri de linie",
    .mixed = L"{0}, amestecate",
    .reopenAs = L"Redeschide ca",
    .convertTo = L"Convertește în",
    .opening = L"Se deschide {0}",
    .notOpened = L"{0} nu a putut fi deschis.",
    .notSaved = L"{0} nu a putut fi salvat.",
    .tooLarge = L"Fișierele mai mari de 1 GB nu sunt acceptate.",
    .notReadable = L"Fișierul nu poate fi citit ca {0} fără a-l modifica.",
    .someLost = L"S-ar pierde caractere",
    .characterLost = L"Caracterul „{0}” din linia {1} nu există în {2}. Încă nu s-a salvat nimic.",
    .saveAsUtf8 = L"Salvează ca UTF-8",
    .oldFileRemains = L"Versiunea anterioară se află încă aici: {0}",
    .changedOutside = L"Fișierul s-a modificat",
    .changedWhileEditing = L"Alt program a modificat {0}, iar textul tău are modificări nesalvate.",
    .keepMine = L"Păstrează textul meu",
    .reload = L"Reîncarcă",
    .reloaded = L"{0} a fost modificat de alt program și reîncărcat.",
    .gone = L"{0} nu mai există. Textul este încă deschis aici.",
    .changedBeforeSaving =
        L"Alt program a modificat {0} de la deschidere. Prin suprascriere, acele modificări se pierd.",
    .overwrite = L"Suprascrie",
    .discardForReopening = L"Modificările nesalvate se pierd dacă fișierul este citit din nou.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
