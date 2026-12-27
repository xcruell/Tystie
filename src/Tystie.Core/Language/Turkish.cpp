#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Turkish{
    .menu = L"Menü",
    .newFile = L"Yeni dosya",
    .open = L"Aç",
    .recentFiles = L"Son kullanılanlar",
    .saveAs = L"Farklı kaydet",
    .undo = L"Geri al",
    .redo = L"Yinele",
    .cut = L"Kes",
    .copy = L"Kopyala",
    .paste = L"Yapıştır",
    .remove = L"Sil",
    .selectAll = L"Tümünü seç",
    .goToLine = L"Satıra git",
    .nextTab = L"Sonraki sekme",
    .previousTab = L"Önceki sekme",
    .untitled = L"Adsız {0}",
    .editor = L"Metin",
    .place = L"Satır {0}, sütun {1}",
    .selected = L"{0} seçili",
    .lineNumber = L"Satır numarası",
    .encoding = L"Kodlama",
    .lineEndings = L"Satır sonları",
    .mixed = L"{0}, karışık",
    .reopenAs = L"Farklı kodlamayla yeniden aç",
    .convertTo = L"Dönüştür",
    .opening = L"{0} açılıyor",
    .notOpened = L"{0} açılamadı.",
    .notSaved = L"{0} kaydedilemedi.",
    .tooLarge = L"1 GB’den büyük dosyalar desteklenmiyor.",
    .notReadable = L"Dosya değiştirilmeden {0} olarak okunamıyor.",
    .someLost = L"Karakterler kaybolacak",
    .characterLost = L"“{0}” karakteri (satır {1}), {2} içinde yok. Henüz hiçbir şey kaydedilmedi.",
    .saveAsUtf8 = L"UTF-8 olarak kaydet",
    .oldFileRemains = L"Önceki sürüm hâlâ burada: {0}",
    .changedOutside = L"Dosya değişti",
    .changedWhileEditing =
        L"Başka bir program {0} dosyasını değiştirdi ve metninizde kaydedilmemiş değişiklikler var.",
    .keepMine = L"Metnimi koru",
    .reload = L"Yeniden yükle",
    .reloaded = L"{0} başka bir program tarafından değiştirildi ve yeniden yüklendi.",
    .gone = L"{0} artık yok. Metin burada hâlâ açık.",
    .changedBeforeSaving = L"Başka bir program {0} dosyasını açıldığından beri değiştirdi. Üzerine "
                           L"yazarsanız bu değişiklikler kaybolur.",
    .overwrite = L"Üzerine yaz",
    .discardForReopening = L"Dosya yeniden okunursa kaydedilmemiş değişiklikleriniz kaybolur.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
