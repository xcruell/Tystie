#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Italian{
    .menu = L"Menu",
    .newFile = L"Nuovo file",
    .open = L"Apri",
    .recentFiles = L"Usati di recente",
    .saveAs = L"Salva con nome",
    .undo = L"Annulla",
    .redo = L"Ripeti",
    .cut = L"Taglia",
    .copy = L"Copia",
    .paste = L"Incolla",
    .remove = L"Elimina",
    .selectAll = L"Seleziona tutto",
    .goToLine = L"Vai alla riga",
    .nextTab = L"Scheda successiva",
    .previousTab = L"Scheda precedente",
    .untitled = L"Senza titolo {0}",
    .editor = L"Testo",
    .place = L"Riga {0}, colonna {1}",
    .selected = L"{0} selezionati",
    .lineNumber = L"Numero di riga",
    .encoding = L"Codifica",
    .lineEndings = L"Fine riga",
    .mixed = L"{0}, misti",
    .reopenAs = L"Riapri come",
    .convertTo = L"Converti in",
    .opening = L"Apertura di {0}",
    .notOpened = L"Impossibile aprire {0}.",
    .notSaved = L"Impossibile salvare {0}.",
    .tooLarge = L"I file di oltre 1 GB non sono supportati.",
    .notReadable = L"Il file non può essere letto come {0} senza modificarlo.",
    .someLost = L"Alcuni caratteri andrebbero persi",
    .characterLost = L"Il carattere «{0}» alla riga {1} non esiste in {2}. Non è stato ancora salvato nulla.",
    .saveAsUtf8 = L"Salva come UTF-8",
    .oldFileRemains = L"La versione precedente si trova ancora qui: {0}",
    .changedOutside = L"Il file è cambiato",
    .changedWhileEditing =
        L"Un altro programma ha modificato {0} e il tuo testo contiene modifiche non salvate.",
    .keepMine = L"Mantieni il mio testo",
    .reload = L"Ricarica",
    .reloaded = L"{0} è stato modificato da un altro programma e ricaricato.",
    .gone = L"{0} non esiste più. Il testo è ancora aperto qui.",
    .changedBeforeSaving = L"Un altro programma ha modificato {0} dopo l’apertura. Sovrascrivendo, quelle "
                           L"modifiche andranno perse.",
    .overwrite = L"Sovrascrivi",
    .discardForReopening = L"Le modifiche non salvate andranno perse se il file viene riletto.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
