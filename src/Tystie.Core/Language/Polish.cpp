#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Polish{
    .menu = L"Menu",
    .newFile = L"Nowy plik",
    .open = L"Otwórz",
    .recentFiles = L"Ostatnio używane",
    .saveAs = L"Zapisz jako",
    .undo = L"Cofnij",
    .redo = L"Ponów",
    .cut = L"Wytnij",
    .copy = L"Kopiuj",
    .paste = L"Wklej",
    .remove = L"Usuń",
    .selectAll = L"Zaznacz wszystko",
    .goToLine = L"Przejdź do wiersza",
    .nextTab = L"Następna karta",
    .previousTab = L"Poprzednia karta",
    .untitled = L"Bez tytułu {0}",
    .editor = L"Tekst",
    .place = L"Wiersz {0}, kolumna {1}",
    .selected = L"Zaznaczono: {0}",
    .lineNumber = L"Numer wiersza",
    .encoding = L"Kodowanie",
    .lineEndings = L"Końce wierszy",
    .mixed = L"{0}, mieszane",
    .reopenAs = L"Otwórz ponownie jako",
    .convertTo = L"Konwertuj na",
    .opening = L"Otwieranie {0}",
    .notOpened = L"Nie można otworzyć {0}.",
    .notSaved = L"Nie można zapisać {0}.",
    .tooLarge = L"Pliki większe niż 1 GB nie są obsługiwane.",
    .notReadable = L"Pliku nie można odczytać jako {0} bez jego zmiany.",
    .someLost = L"Znaki zostałyby utracone",
    .characterLost = L"Znak „{0}” w wierszu {1} nie istnieje w {2}. Nic jeszcze nie zapisano.",
    .saveAsUtf8 = L"Zapisz jako UTF-8",
    .oldFileRemains = L"Poprzednia wersja nadal znajduje się tutaj: {0}",
    .changedOutside = L"Plik został zmieniony",
    .changedWhileEditing = L"Inny program zmienił {0}, a tekst zawiera niezapisane zmiany.",
    .keepMine = L"Zachowaj mój tekst",
    .reload = L"Wczytaj ponownie",
    .reloaded = L"Plik {0} został zmieniony przez inny program i wczytany ponownie.",
    .gone = L"Plik {0} już nie istnieje. Tekst jest tu nadal otwarty.",
    .changedBeforeSaving = L"Inny program zmienił {0} od czasu otwarcia. Zastąpienie usunie te zmiany.",
    .overwrite = L"Zastąp",
    .discardForReopening = L"Niezapisane zmiany zostaną utracone, jeśli plik zostanie odczytany ponownie.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
