#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Swedish{
    .menu = L"Meny",
    .newFile = L"Ny fil",
    .open = L"Öppna",
    .recentFiles = L"Senast använda",
    .saveAs = L"Spara som",
    .undo = L"Ångra",
    .redo = L"Gör om",
    .cut = L"Klipp ut",
    .copy = L"Kopiera",
    .paste = L"Klistra in",
    .remove = L"Ta bort",
    .selectAll = L"Markera allt",
    .goToLine = L"Gå till rad",
    .nextTab = L"Nästa flik",
    .previousTab = L"Föregående flik",
    .untitled = L"Namnlös {0}",
    .editor = L"Text",
    .place = L"Rad {0}, kolumn {1}",
    .selected = L"{0} markerade",
    .lineNumber = L"Radnummer",
    .encoding = L"Teckenkodning",
    .lineEndings = L"Radslut",
    .mixed = L"{0}, blandade",
    .reopenAs = L"Öppna igen som",
    .convertTo = L"Konvertera till",
    .opening = L"Öppnar {0}",
    .notOpened = L"{0} kunde inte öppnas.",
    .notSaved = L"{0} kunde inte sparas.",
    .tooLarge = L"Filer större än 1 GB stöds inte.",
    .notReadable = L"Filen kan inte läsas som {0} utan att ändras.",
    .someLost = L"Tecken skulle gå förlorade",
    .characterLost = L"Tecknet ”{0}” på rad {1} finns inte i {2}. Inget har sparats ännu.",
    .saveAsUtf8 = L"Spara som UTF-8",
    .oldFileRemains = L"Den tidigare versionen finns kvar här: {0}",
    .changedOutside = L"Filen har ändrats",
    .changedWhileEditing = L"Ett annat program har ändrat {0}, och din text har osparade ändringar.",
    .keepMine = L"Behåll min text",
    .reload = L"Läs in igen",
    .reloaded = L"{0} ändrades av ett annat program och har lästs in igen.",
    .gone = L"{0} finns inte längre. Texten är fortfarande öppen här.",
    .changedBeforeSaving = L"Ett annat program har ändrat {0} sedan filen öppnades. Om du skriver över den "
                           L"går de ändringarna förlorade.",
    .overwrite = L"Skriv över",
    .discardForReopening = L"Dina osparade ändringar går förlorade om filen läses in igen.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
