#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Finnish{
    .menu = L"Valikko",
    .newFile = L"Uusi tiedosto",
    .open = L"Avaa",
    .recentFiles = L"Viimeksi käytetyt",
    .saveAs = L"Tallenna nimellä",
    .undo = L"Kumoa",
    .redo = L"Tee uudelleen",
    .cut = L"Leikkaa",
    .copy = L"Kopioi",
    .paste = L"Liitä",
    .remove = L"Poista",
    .selectAll = L"Valitse kaikki",
    .goToLine = L"Siirry riville",
    .nextTab = L"Seuraava välilehti",
    .previousTab = L"Edellinen välilehti",
    .untitled = L"Nimetön {0}",
    .editor = L"Teksti",
    .place = L"Rivi {0}, sarake {1}",
    .selected = L"{0} valittu",
    .lineNumber = L"Rivinumero",
    .encoding = L"Merkistö",
    .lineEndings = L"Rivinvaihdot",
    .mixed = L"{0}, sekalaisia",
    .reopenAs = L"Avaa uudelleen muodossa",
    .convertTo = L"Muunna muotoon",
    .opening = L"Avataan {0}",
    .notOpened = L"Tiedostoa {0} ei voitu avata.",
    .notSaved = L"Tiedostoa {0} ei voitu tallentaa.",
    .tooLarge = L"Yli 1 Gt:n tiedostoja ei tueta.",
    .notReadable = L"Tiedostoa ei voi lukea muodossa {0} muuttamatta sitä.",
    .someLost = L"Merkkejä katoaisi",
    .characterLost = L"Merkkiä ”{0}” rivillä {1} ei ole merkistössä {2}. Mitään ei ole vielä tallennettu.",
    .saveAsUtf8 = L"Tallenna UTF-8-muodossa",
    .oldFileRemains = L"Edellinen versio on yhä täällä: {0}",
    .changedOutside = L"Tiedosto on muuttunut",
    .changedWhileEditing =
        L"Toinen ohjelma on muuttanut tiedostoa {0}, ja tekstissäsi on tallentamattomia muutoksia.",
    .keepMine = L"Pidä oma tekstini",
    .reload = L"Lataa uudelleen",
    .reloaded = L"Toinen ohjelma muutti tiedostoa {0}, ja se ladattiin uudelleen.",
    .gone = L"Tiedostoa {0} ei enää ole. Teksti on yhä auki täällä.",
    .changedBeforeSaving =
        L"Toinen ohjelma on muuttanut tiedostoa {0} avaamisen jälkeen. Korvaaminen hävittää nuo muutokset.",
    .overwrite = L"Korvaa",
    .discardForReopening = L"Tallentamattomat muutokset menetetään, jos tiedosto luetaan uudelleen.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
