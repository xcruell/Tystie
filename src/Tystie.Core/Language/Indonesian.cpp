#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Indonesian{
    .menu = L"Menu",
    .newFile = L"File baru",
    .open = L"Buka",
    .recentFiles = L"Baru saja digunakan",
    .saveAs = L"Simpan sebagai",
    .undo = L"Urungkan",
    .redo = L"Ulangi",
    .cut = L"Potong",
    .copy = L"Salin",
    .paste = L"Tempel",
    .remove = L"Hapus",
    .selectAll = L"Pilih semua",
    .goToLine = L"Buka baris",
    .nextTab = L"Tab berikutnya",
    .previousTab = L"Tab sebelumnya",
    .untitled = L"Tanpa judul {0}",
    .editor = L"Teks",
    .place = L"Baris {0}, kolom {1}",
    .selected = L"{0} dipilih",
    .lineNumber = L"Nomor baris",
    .encoding = L"Pengodean",
    .lineEndings = L"Akhir baris",
    .mixed = L"{0}, campuran",
    .reopenAs = L"Buka ulang sebagai",
    .convertTo = L"Ubah ke",
    .opening = L"Membuka {0}",
    .notOpened = L"{0} tidak dapat dibuka.",
    .notSaved = L"{0} tidak dapat disimpan.",
    .tooLarge = L"File lebih dari 1 GB tidak didukung.",
    .notReadable = L"File tidak dapat dibaca sebagai {0} tanpa mengubahnya.",
    .someLost = L"Ada karakter yang akan hilang",
    .characterLost = L"Karakter “{0}” di baris {1} tidak ada dalam {2}. Belum ada yang disimpan.",
    .saveAsUtf8 = L"Simpan sebagai UTF-8",
    .oldFileRemains = L"Versi sebelumnya masih ada di sini: {0}",
    .changedOutside = L"File telah berubah",
    .changedWhileEditing =
        L"Program lain telah mengubah {0}, dan teks Anda memiliki perubahan yang belum disimpan.",
    .keepMine = L"Pertahankan teks saya",
    .reload = L"Muat ulang",
    .reloaded = L"{0} diubah oleh program lain dan telah dimuat ulang.",
    .gone = L"{0} sudah tidak ada. Teksnya masih terbuka di sini.",
    .changedBeforeSaving =
        L"Program lain telah mengubah {0} sejak dibuka. Jika ditimpa, perubahan itu akan hilang.",
    .overwrite = L"Timpa",
    .discardForReopening = L"Perubahan yang belum disimpan akan hilang jika file dibaca ulang.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
