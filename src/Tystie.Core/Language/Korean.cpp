#include "Language/Texts.h"

namespace tystie
{

constexpr Texts Korean{
    .menu = L"메뉴",
    .newFile = L"새 파일",
    .open = L"열기",
    .recentFiles = L"최근 사용한 파일",
    .saveAs = L"다른 이름으로 저장",
    .undo = L"실행 취소",
    .redo = L"다시 실행",
    .cut = L"잘라내기",
    .copy = L"복사",
    .paste = L"붙여넣기",
    .remove = L"삭제",
    .selectAll = L"모두 선택",
    .goToLine = L"줄로 이동",
    .nextTab = L"다음 탭",
    .previousTab = L"이전 탭",
    .untitled = L"제목 없음 {0}",
    .editor = L"텍스트",
    .place = L"{0}줄, {1}열",
    .selected = L"{0}자 선택됨",
    .lineNumber = L"줄 번호",
    .encoding = L"인코딩",
    .lineEndings = L"줄 끝",
    .mixed = L"{0}, 혼합",
    .reopenAs = L"다음으로 다시 열기",
    .convertTo = L"다음으로 변환",
    .opening = L"{0} 여는 중",
    .notOpened = L"{0}을(를) 열 수 없습니다.",
    .notSaved = L"{0}을(를) 저장할 수 없습니다.",
    .tooLarge = L"1GB가 넘는 파일은 지원되지 않습니다.",
    .notReadable = L"내용을 바꾸지 않고 {0}(으)로 읽을 수 없습니다.",
    .someLost = L"문자가 손실됩니다",
    .characterLost = L"문자 “{0}”({1}번째 줄)은(는) {2}에 없습니다. 아직 아무것도 저장되지 않았습니다.",
    .saveAsUtf8 = L"UTF-8로 저장",
    .oldFileRemains = L"이전 버전이 아직 여기에 있습니다: {0}",
    .changedOutside = L"파일이 변경되었습니다",
    .changedWhileEditing =
        L"다른 프로그램이 {0}을(를) 변경했으며 텍스트에 저장하지 않은 변경 사항이 있습니다.",
    .keepMine = L"내 텍스트 유지",
    .reload = L"다시 불러오기",
    .reloaded = L"{0}이(가) 다른 프로그램에서 변경되어 다시 불러왔습니다.",
    .gone = L"{0}이(가) 더 이상 없습니다. 텍스트는 여기에 열려 있습니다.",
    .changedBeforeSaving =
        L"파일을 연 후 다른 프로그램이 {0}을(를) 변경했습니다. 덮어쓰면 해당 변경 사항이 사라집니다.",
    .overwrite = L"덮어쓰기",
    .discardForReopening = L"파일을 다시 읽으면 저장하지 않은 변경 사항이 사라집니다.",
    .credits = L"Scintilla, Lexilla (Neil Hodgson) · WinUIEdit (Breece Walker) · Fluent UI System Icons "
               L"(Microsoft, MIT) · circle-flags (HatScripts, MIT)",
};

} // namespace tystie
