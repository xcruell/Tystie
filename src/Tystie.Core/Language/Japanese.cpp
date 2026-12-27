#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Japanese{
    .menu = L"メニュー",
    .newFile = L"新規ファイル",
    .open = L"開く",
    .recentFiles = L"最近使ったファイル",
    .saveAs = L"名前を付けて保存",
    .undo = L"元に戻す",
    .redo = L"やり直し",
    .cut = L"切り取り",
    .copy = L"コピー",
    .paste = L"貼り付け",
    .remove = L"削除",
    .selectAll = L"すべて選択",
    .goToLine = L"行へ移動",
    .nextTab = L"次のタブ",
    .previousTab = L"前のタブ",
    .untitled = L"無題 {0}",
    .editor = L"テキスト",
    .place = L"{0} 行、{1} 列",
    .selected = L"{0} 文字を選択",
    .lineNumber = L"行番号",
    .encoding = L"文字コード",
    .lineEndings = L"改行コード",
    .mixed = L"{0}、混在",
    .reopenAs = L"文字コードを指定して開き直す",
    .convertTo = L"変換先",
    .opening = L"{0} を開いています",
    .notOpened = L"{0} を開けませんでした。",
    .notSaved = L"{0} を保存できませんでした。",
    .tooLarge = L"1 GB を超えるファイルには対応していません。",
    .notReadable = L"内容を変えずに {0} として読み取ることはできません。",
    .someLost = L"文字が失われます",
    .characterLost = L"文字「{0}」（{1} 行目）は {2} にありません。まだ何も保存されていません。",
    .saveAsUtf8 = L"UTF-8 で保存",
    .oldFileRemains = L"以前のバージョンがまだここにあります: {0}",
    .changedOutside = L"ファイルが変更されました",
    .changedWhileEditing =
        L"別のプログラムが {0} を変更しましたが、テキストには保存していない変更があります。",
    .keepMine = L"自分のテキストを残す",
    .reload = L"再読み込み",
    .reloaded = L"{0} は別のプログラムによって変更されたため、再読み込みしました。",
    .gone = L"{0} はもう存在しません。テキストはここで開いたままです。",
    .changedBeforeSaving =
        L"{0} は開いた後に別のプログラムによって変更されました。上書きするとその変更は失われます。",
    .overwrite = L"上書き",
    .discardForReopening = L"ファイルを読み直すと、保存していない変更は失われます。",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
