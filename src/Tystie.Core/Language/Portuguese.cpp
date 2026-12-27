#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Portuguese{
    .menu = L"Menu",
    .newFile = L"Novo arquivo",
    .open = L"Abrir",
    .recentFiles = L"Usados recentemente",
    .saveAs = L"Salvar como",
    .undo = L"Desfazer",
    .redo = L"Refazer",
    .cut = L"Recortar",
    .copy = L"Copiar",
    .paste = L"Colar",
    .remove = L"Excluir",
    .selectAll = L"Selecionar tudo",
    .goToLine = L"Ir para a linha",
    .nextTab = L"Próxima aba",
    .previousTab = L"Aba anterior",
    .untitled = L"Sem título {0}",
    .editor = L"Texto",
    .place = L"Linha {0}, coluna {1}",
    .selected = L"{0} selecionados",
    .lineNumber = L"Número da linha",
    .encoding = L"Codificação",
    .lineEndings = L"Finais de linha",
    .mixed = L"{0}, misturados",
    .reopenAs = L"Reabrir como",
    .convertTo = L"Converter para",
    .opening = L"Abrindo {0}",
    .notOpened = L"Não foi possível abrir {0}.",
    .notSaved = L"Não foi possível salvar {0}.",
    .tooLarge = L"Arquivos com mais de 1 GB não são compatíveis.",
    .notReadable = L"O arquivo não pode ser lido como {0} sem ser alterado.",
    .someLost = L"Caracteres seriam perdidos",
    .characterLost = L"O caractere “{0}” na linha {1} não existe em {2}. Nada foi salvo ainda.",
    .saveAsUtf8 = L"Salvar como UTF-8",
    .oldFileRemains = L"A versão anterior ainda está aqui: {0}",
    .changedOutside = L"O arquivo mudou",
    .changedWhileEditing = L"Outro programa alterou {0}, e seu texto tem alterações não salvas.",
    .keepMine = L"Manter meu texto",
    .reload = L"Recarregar",
    .reloaded = L"{0} foi alterado por outro programa e recarregado.",
    .gone = L"{0} não existe mais. O texto continua aberto aqui.",
    .changedBeforeSaving =
        L"Outro programa alterou {0} desde que foi aberto. Ao substituir, essas alterações serão perdidas.",
    .overwrite = L"Substituir",
    .discardForReopening = L"Suas alterações não salvas serão perdidas se o arquivo for lido novamente.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
