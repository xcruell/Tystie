#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Russian{
    .menu = L"Меню",
    .newFile = L"Новый файл",
    .open = L"Открыть",
    .recentFiles = L"Недавние",
    .saveAs = L"Сохранить как",
    .undo = L"Отменить",
    .redo = L"Повторить",
    .cut = L"Вырезать",
    .copy = L"Копировать",
    .paste = L"Вставить",
    .remove = L"Удалить",
    .selectAll = L"Выделить всё",
    .goToLine = L"Перейти к строке",
    .nextTab = L"Следующая вкладка",
    .previousTab = L"Предыдущая вкладка",
    .untitled = L"Без имени {0}",
    .editor = L"Текст",
    .place = L"Строка {0}, столбец {1}",
    .selected = L"Выделено: {0}",
    .lineNumber = L"Номер строки",
    .encoding = L"Кодировка",
    .lineEndings = L"Концы строк",
    .mixed = L"{0}, смешанные",
    .reopenAs = L"Открыть заново как",
    .convertTo = L"Преобразовать в",
    .opening = L"Открывается {0}",
    .notOpened = L"Не удалось открыть {0}.",
    .notSaved = L"Не удалось сохранить {0}.",
    .tooLarge = L"Файлы больше 1 ГБ не поддерживаются.",
    .notReadable = L"Файл нельзя прочитать как {0}, не изменив его.",
    .someLost = L"Символы будут потеряны",
    .characterLost = L"Символа «{0}» из строки {1} нет в {2}. Пока ничего не сохранено.",
    .saveAsUtf8 = L"Сохранить в UTF-8",
    .oldFileRemains = L"Прежняя версия всё ещё находится здесь: {0}",
    .changedOutside = L"Файл изменился",
    .changedWhileEditing = L"Другая программа изменила {0}, а в вашем тексте есть несохранённые изменения.",
    .keepMine = L"Оставить мой текст",
    .reload = L"Загрузить заново",
    .reloaded = L"Файл {0} изменён другой программой и загружен заново.",
    .gone = L"Файла {0} больше нет. Текст всё ещё открыт здесь.",
    .changedBeforeSaving =
        L"Другая программа изменила {0} после открытия. При перезаписи эти изменения будут потеряны.",
    .overwrite = L"Перезаписать",
    .discardForReopening = L"Если прочитать файл заново, несохранённые изменения будут потеряны.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
