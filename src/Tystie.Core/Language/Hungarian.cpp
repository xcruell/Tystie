#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Hungarian{
    .menu = L"Menü",
    .newFile = L"Új fájl",
    .open = L"Megnyitás",
    .recentFiles = L"Legutóbb használt",
    .saveAs = L"Mentés másként",
    .undo = L"Visszavonás",
    .redo = L"Ismét",
    .cut = L"Kivágás",
    .copy = L"Másolás",
    .paste = L"Beillesztés",
    .remove = L"Törlés",
    .selectAll = L"Összes kijelölése",
    .goToLine = L"Ugrás sorra",
    .nextTab = L"Következő lap",
    .previousTab = L"Előző lap",
    .untitled = L"Névtelen {0}",
    .editor = L"Szöveg",
    .place = L"{0}. sor, {1}. oszlop",
    .selected = L"{0} kijelölve",
    .lineNumber = L"Sorszám",
    .encoding = L"Kódolás",
    .lineEndings = L"Sorvégek",
    .mixed = L"{0}, vegyes",
    .reopenAs = L"Újranyitás mint",
    .convertTo = L"Átalakítás erre",
    .opening = L"{0} megnyitása",
    .notOpened = L"{0} nem nyitható meg.",
    .notSaved = L"{0} nem menthető.",
    .tooLarge = L"Az 1 GB-nál nagyobb fájlok nem támogatottak.",
    .notReadable = L"A fájl nem olvasható {0} kódolással a tartalma megváltoztatása nélkül.",
    .someLost = L"Karakterek vesznének el",
    .characterLost = L"A(z) „{0}” karakter ({1}. sor) nem létezik ebben: {2}. Még semmi sem lett elmentve.",
    .saveAsUtf8 = L"Mentés UTF-8 kódolással",
    .oldFileRemains = L"Az előző változat még itt van: {0}",
    .changedOutside = L"A fájl megváltozott",
    .changedWhileEditing =
        L"Egy másik program módosította ezt: {0}, és a szövegednek nem mentett módosításai vannak.",
    .keepMine = L"Saját szöveg megtartása",
    .reload = L"Újratöltés",
    .reloaded = L"{0}: egy másik program módosította, ezért újra be lett töltve.",
    .gone = L"{0} már nem létezik. A szöveg itt még nyitva van.",
    .changedBeforeSaving =
        L"Egy másik program a megnyitás óta módosította ezt: {0}. Felülíráskor azok a módosítások elvesznek.",
    .overwrite = L"Felülírás",
    .discardForReopening = L"A nem mentett módosítások elvesznek, ha a fájl újra be lesz olvasva.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
