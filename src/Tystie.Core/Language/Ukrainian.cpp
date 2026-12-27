#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Ukrainian{
    .menu = L"Меню",
    .newFile = L"Новий файл",
    .open = L"Відкрити",
    .recentFiles = L"Нещодавні",
    .saveAs = L"Зберегти як",
    .undo = L"Скасувати",
    .redo = L"Повторити",
    .cut = L"Вирізати",
    .copy = L"Копіювати",
    .paste = L"Вставити",
    .remove = L"Видалити",
    .selectAll = L"Виділити все",
    .goToLine = L"Перейти до рядка",
    .nextTab = L"Наступна вкладка",
    .previousTab = L"Попередня вкладка",
    .untitled = L"Без назви {0}",
    .editor = L"Текст",
    .place = L"Рядок {0}, стовпець {1}",
    .selected = L"Виділено: {0}",
    .lineNumber = L"Номер рядка",
    .encoding = L"Кодування",
    .lineEndings = L"Кінці рядків",
    .mixed = L"{0}, змішані",
    .reopenAs = L"Відкрити знову як",
    .convertTo = L"Перетворити на",
    .opening = L"Відкривається {0}",
    .notOpened = L"Не вдалося відкрити {0}.",
    .notSaved = L"Не вдалося зберегти {0}.",
    .tooLarge = L"Файли понад 1 ГБ не підтримуються.",
    .notReadable = L"Файл не можна прочитати як {0}, не змінивши його.",
    .someLost = L"Символи буде втрачено",
    .characterLost = L"Символу «{0}» з рядка {1} немає в {2}. Поки що нічого не збережено.",
    .saveAsUtf8 = L"Зберегти в UTF-8",
    .oldFileRemains = L"Попередня версія досі тут: {0}",
    .changedOutside = L"Файл змінився",
    .changedWhileEditing = L"Інша програма змінила {0}, а у вашому тексті є незбережені зміни.",
    .keepMine = L"Залишити мій текст",
    .reload = L"Завантажити знову",
    .reloaded = L"Файл {0} змінено іншою програмою й завантажено знову.",
    .gone = L"Файлу {0} більше немає. Текст досі відкритий тут.",
    .changedBeforeSaving =
        L"Інша програма змінила {0} після відкриття. Під час перезапису ці зміни буде втрачено.",
    .overwrite = L"Перезаписати",
    .discardForReopening = L"Якщо прочитати файл знову, незбережені зміни буде втрачено.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
