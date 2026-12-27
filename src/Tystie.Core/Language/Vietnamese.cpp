#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Vietnamese{
    .menu = L"Menu",
    .newFile = L"Tệp mới",
    .open = L"Mở",
    .recentFiles = L"Dùng gần đây",
    .saveAs = L"Lưu thành",
    .undo = L"Hoàn tác",
    .redo = L"Làm lại",
    .cut = L"Cắt",
    .copy = L"Sao chép",
    .paste = L"Dán",
    .remove = L"Xóa",
    .selectAll = L"Chọn tất cả",
    .goToLine = L"Đi tới dòng",
    .nextTab = L"Thẻ tiếp theo",
    .previousTab = L"Thẻ trước",
    .untitled = L"Không tên {0}",
    .editor = L"Văn bản",
    .place = L"Dòng {0}, cột {1}",
    .selected = L"Đã chọn {0}",
    .lineNumber = L"Số dòng",
    .encoding = L"Mã hóa",
    .lineEndings = L"Kết thúc dòng",
    .mixed = L"{0}, hỗn hợp",
    .reopenAs = L"Mở lại bằng",
    .convertTo = L"Chuyển đổi sang",
    .opening = L"Đang mở {0}",
    .notOpened = L"Không thể mở {0}.",
    .notSaved = L"Không thể lưu {0}.",
    .tooLarge = L"Không hỗ trợ tệp lớn hơn 1 GB.",
    .notReadable = L"Không thể đọc tệp dưới dạng {0} mà không làm thay đổi tệp.",
    .someLost = L"Một số ký tự sẽ bị mất",
    .characterLost = L"Ký tự “{0}” ở dòng {1} không có trong {2}. Chưa có gì được lưu.",
    .saveAsUtf8 = L"Lưu bằng UTF-8",
    .oldFileRemains = L"Phiên bản trước vẫn còn ở đây: {0}",
    .changedOutside = L"Tệp đã thay đổi",
    .changedWhileEditing = L"Chương trình khác đã thay đổi {0}, và văn bản của bạn có thay đổi chưa lưu.",
    .keepMine = L"Giữ văn bản của tôi",
    .reload = L"Tải lại",
    .reloaded = L"{0} đã bị chương trình khác thay đổi và được tải lại.",
    .gone = L"{0} không còn tồn tại. Văn bản vẫn đang mở ở đây.",
    .changedBeforeSaving =
        L"Chương trình khác đã thay đổi {0} kể từ khi mở. Nếu ghi đè, các thay đổi đó sẽ mất.",
    .overwrite = L"Ghi đè",
    .discardForReopening = L"Các thay đổi chưa lưu sẽ mất nếu đọc lại tệp.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
