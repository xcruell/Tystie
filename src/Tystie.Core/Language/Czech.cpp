#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Czech{
    .menu = L"Nabídka",
    .newFile = L"Nový soubor",
    .open = L"Otevřít",
    .recentFiles = L"Naposledy použité",
    .saveAs = L"Uložit jako",
    .undo = L"Zpět",
    .redo = L"Znovu",
    .cut = L"Vyjmout",
    .copy = L"Kopírovat",
    .paste = L"Vložit",
    .remove = L"Odstranit",
    .selectAll = L"Vybrat vše",
    .goToLine = L"Přejít na řádek",
    .nextTab = L"Další karta",
    .previousTab = L"Předchozí karta",
    .untitled = L"Bez názvu {0}",
    .editor = L"Text",
    .place = L"Řádek {0}, sloupec {1}",
    .selected = L"Vybráno: {0}",
    .lineNumber = L"Číslo řádku",
    .encoding = L"Kódování",
    .lineEndings = L"Konce řádků",
    .mixed = L"{0}, smíšené",
    .reopenAs = L"Znovu otevřít jako",
    .convertTo = L"Převést na",
    .opening = L"Otevírá se {0}",
    .notOpened = L"{0} se nepodařilo otevřít.",
    .notSaved = L"{0} se nepodařilo uložit.",
    .tooLarge = L"Soubory větší než 1 GB nejsou podporovány.",
    .notReadable = L"Soubor nelze přečíst jako {0}, aniž by se změnil.",
    .someLost = L"Znaky by se ztratily",
    .characterLost = L"Znak „{0}“ na řádku {1} v {2} neexistuje. Zatím nebylo nic uloženo.",
    .saveAsUtf8 = L"Uložit jako UTF-8",
    .oldFileRemains = L"Předchozí verze je stále zde: {0}",
    .changedOutside = L"Soubor se změnil",
    .changedWhileEditing = L"Jiný program změnil {0} a váš text obsahuje neuložené změny.",
    .keepMine = L"Ponechat můj text",
    .reload = L"Načíst znovu",
    .reloaded = L"{0} změnil jiný program a soubor byl znovu načten.",
    .gone = L"{0} už neexistuje. Text je zde stále otevřený.",
    .changedBeforeSaving = L"Jiný program změnil {0} od otevření. Přepsáním se tyto změny ztratí.",
    .overwrite = L"Přepsat",
    .discardForReopening = L"Pokud se soubor načte znovu, neuložené změny se ztratí.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
