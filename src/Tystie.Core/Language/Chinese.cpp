#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Chinese{
    .menu = L"菜单",
    .newFile = L"新建文件",
    .open = L"打开",
    .recentFiles = L"最近使用",
    .saveAs = L"另存为",
    .undo = L"撤销",
    .redo = L"重做",
    .cut = L"剪切",
    .copy = L"复制",
    .paste = L"粘贴",
    .remove = L"删除",
    .selectAll = L"全选",
    .goToLine = L"转到行",
    .nextTab = L"下一个标签页",
    .previousTab = L"上一个标签页",
    .untitled = L"未命名 {0}",
    .editor = L"文本",
    .place = L"第 {0} 行，第 {1} 列",
    .selected = L"已选择 {0} 个字符",
    .lineNumber = L"行号",
    .encoding = L"编码",
    .lineEndings = L"行尾符",
    .mixed = L"{0}，混合",
    .reopenAs = L"重新打开为",
    .convertTo = L"转换为",
    .opening = L"正在打开 {0}",
    .notOpened = L"无法打开 {0}。",
    .notSaved = L"无法保存 {0}。",
    .tooLarge = L"不支持超过 1 GB 的文件。",
    .notReadable = L"无法在不更改文件的情况下以 {0} 读取。",
    .someLost = L"部分字符将会丢失",
    .characterLost = L"字符“{0}”（第 {1} 行）在 {2} 中不存在。尚未保存任何内容。",
    .saveAsUtf8 = L"另存为 UTF-8",
    .oldFileRemains = L"旧版本仍在此处：{0}",
    .changedOutside = L"文件已更改",
    .changedWhileEditing = L"其他程序更改了 {0}，而你的文本有未保存的更改。",
    .keepMine = L"保留我的文本",
    .reload = L"重新加载",
    .reloaded = L"{0} 已被其他程序更改并重新加载。",
    .gone = L"{0} 已不存在。文本仍在此处打开。",
    .changedBeforeSaving = L"自打开以来，其他程序更改了 {0}。覆盖会丢失这些更改。",
    .overwrite = L"覆盖",
    .discardForReopening = L"重新读取文件会丢失未保存的更改。",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
