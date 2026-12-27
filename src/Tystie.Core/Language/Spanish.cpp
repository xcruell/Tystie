#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Spanish{
    .menu = L"Menú",
    .newFile = L"Archivo nuevo",
    .open = L"Abrir",
    .recentFiles = L"Usados recientemente",
    .saveAs = L"Guardar como",
    .undo = L"Deshacer",
    .redo = L"Rehacer",
    .cut = L"Cortar",
    .copy = L"Copiar",
    .paste = L"Pegar",
    .remove = L"Eliminar",
    .selectAll = L"Seleccionar todo",
    .goToLine = L"Ir a la línea",
    .nextTab = L"Pestaña siguiente",
    .previousTab = L"Pestaña anterior",
    .untitled = L"Sin título {0}",
    .editor = L"Texto",
    .place = L"Línea {0}, columna {1}",
    .selected = L"{0} seleccionados",
    .lineNumber = L"Número de línea",
    .encoding = L"Codificación",
    .lineEndings = L"Finales de línea",
    .mixed = L"{0}, mezclados",
    .reopenAs = L"Reabrir como",
    .convertTo = L"Convertir a",
    .opening = L"Abriendo {0}",
    .notOpened = L"No se pudo abrir {0}.",
    .notSaved = L"No se pudo guardar {0}.",
    .tooLarge = L"No se admiten archivos de más de 1 GB.",
    .notReadable = L"El archivo no se puede leer como {0} sin modificarlo.",
    .someLost = L"Se perderían caracteres",
    .characterLost = L"El carácter «{0}» de la línea {1} no existe en {2}. Todavía no se ha guardado nada.",
    .saveAsUtf8 = L"Guardar como UTF-8",
    .oldFileRemains = L"La versión anterior sigue aquí: {0}",
    .changedOutside = L"El archivo ha cambiado",
    .changedWhileEditing = L"Otro programa ha modificado {0} y tu texto tiene cambios sin guardar.",
    .keepMine = L"Conservar mi texto",
    .reload = L"Cargar del disco",
    .reloaded = L"Otro programa modificó {0} y se ha vuelto a cargar.",
    .gone = L"{0} ya no existe. El texto sigue abierto aquí.",
    .changedBeforeSaving =
        L"Otro programa ha modificado {0} desde que se abrió. Si lo sobrescribes, se perderán esos cambios.",
    .overwrite = L"Sobrescribir",
    .discardForReopening = L"Los cambios sin guardar se perderán si se vuelve a leer el archivo.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
