#include "Language/Texts.h"

namespace tystie
{

constexpr Texts French{
    .menu = L"Menu",
    .newFile = L"Nouveau fichier",
    .open = L"Ouvrir",
    .recentFiles = L"Récents",
    .saveAs = L"Enregistrer sous",
    .undo = L"Annuler",
    .redo = L"Rétablir",
    .cut = L"Couper",
    .copy = L"Copier",
    .paste = L"Coller",
    .remove = L"Supprimer",
    .selectAll = L"Tout sélectionner",
    .goToLine = L"Aller à la ligne",
    .nextTab = L"Onglet suivant",
    .previousTab = L"Onglet précédent",
    .untitled = L"Sans titre {0}",
    .editor = L"Texte",
    .place = L"Ligne {0}, colonne {1}",
    .selected = L"{0} sélectionnés",
    .lineNumber = L"Numéro de ligne",
    .encoding = L"Encodage",
    .lineEndings = L"Fins de ligne",
    .mixed = L"{0}, mixtes",
    .reopenAs = L"Rouvrir en",
    .convertTo = L"Convertir en",
    .opening = L"Ouverture de {0}",
    .notOpened = L"Impossible d’ouvrir {0}.",
    .notSaved = L"Impossible d’enregistrer {0}.",
    .tooLarge = L"Les fichiers de plus de 1 Go ne sont pas pris en charge.",
    .notReadable = L"Le fichier ne peut pas être lu en {0} sans être modifié.",
    .someLost = L"Des caractères seraient perdus",
    .characterLost =
        L"Le caractère « {0} » à la ligne {1} n’existe pas en {2}. Rien n’a encore été enregistré.",
    .saveAsUtf8 = L"Enregistrer en UTF-8",
    .oldFileRemains = L"L’ancienne version se trouve encore ici : {0}",
    .changedOutside = L"Le fichier a changé",
    .changedWhileEditing =
        L"Un autre programme a modifié {0}, et votre texte contient des modifications non enregistrées.",
    .keepMine = L"Garder mon texte",
    .reload = L"Recharger",
    .reloaded = L"{0} a été modifié par un autre programme et rechargé.",
    .gone = L"{0} n’existe plus. Le texte est toujours ouvert ici.",
    .changedBeforeSaving =
        L"Un autre programme a modifié {0} depuis son ouverture. L’écraser supprimera ces modifications.",
    .overwrite = L"Écraser",
    .discardForReopening = L"Vos modifications non enregistrées seront perdues si le fichier est relu.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
