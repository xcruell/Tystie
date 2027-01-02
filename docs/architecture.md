# Architecture

Views → view models → Core. Core knows neither XAML nor the program. Windows, themes, dialogs, menus, settings and
languages come from Slipway, see its `docs/parts.md`. Files are only written with its `SafeFileWriter`.

## Tystie.Core

| Part | Responsible for |
|---|---|
| `Documents/TextFormat` | Recognizing and converting encodings and line endings. Decoding fails if the same bytes would not come out again. |
| `Documents/EncodingNames` | Encodings that are offered, and their names |
| `Documents/DocumentLoader` | Reading a file, with progress and cancelling |
| `Documents/FileWatcher` | Noticing changes by other programs, by asking every 1.5 seconds |
| `Session/SessionStore` | The open tabs with their groups, and the backups of texts that are not saved. The file name is made from the content, so a damaged one is noticed. |
| `Languages/` | Reading `assets/languages` and `assets/lexers`, and recognizing the language of a file |
| `Languages/OfferedFiles` | The file types for which Windows may offer Tystie, with their icons |
| `Search/` | Finding and replacing in a text, in files and in folders. `PatternMatcher` is the only class that knows PCRE2. |
| `Markdown/MarkdownDocument` | Turning Markdown into a tree. The only class that knows md4c. |
| `Markdown/MarkdownTree` | Building that tree, including the HTML that is common in README files, and notices such as `[!WARNING]` |
| `Markdown/HtmlPieces` | Splitting HTML into tags and text. Leaves out scripts, styles and comments. |
| `Markdown/PictureContent` | Reading a picture of a document from a file or, if the user allows it, from the internet |
| `Markdown/SvgDrawing`, `Markdown/TextOutline` | Preparing drawings for WinUI, which cannot draw text in SVG: text becomes shapes |
| `Markdown/LinkTarget` | Where a link leads, and which pictures may be shown |
| `Logs/LogClassifier` | How bad a line of a log is. Lines of a stack trace belong to the error above. |
| `Logs/LogFollower` | Reading what is added to files, on one thread for all |
| `Colors/ColorCodes` | Finding colors such as `#3A9BF5` or `hsl()`, and writing another one the same way |
| `Comparison/SequenceComparer` | What two sequences do not have in common |
| `Comparison/TextComparer` | Two texts, line beside line, with the exact places within changed lines |
| `Platform/LaunchRequest` | The command line |
| `Platform/FileManager` | Shows a file in Skerry, or in the Explorer if Skerry is not there |
| `Platform/InstalledFonts` | Whether a font exists |
| `Language/` | All texts, one file per language |

## Tystie.App

| Part | Responsible for |
|---|---|
| `Editor/EditorView` | The only class that talks to Scintilla. Text, history, caret. |
| `Editor/SyntaxPalette` | Turning a color style into the colors of the editor |
| `Editor/ColorSwatches` | The small colors behind the lines, and choosing another color |
| `ViewModels/Document` | What one tab shows |
| `ViewModels/DocumentsViewModel` | Opening, saving, closing, groups of tabs, and what happens when a file changes outside. Asks through `DocumentQuestions`. |
| `ViewModels/SessionViewModel` | Backing up while typing, and bringing everything back at the start |
| `ViewModels/SearchViewModel` | The search in the active document |
| `ViewModels/FolderSearchViewModel` | The search in a folder, and replacing what was chosen |
| `ViewModels/PreviewViewModel` | Reading the active document as Markdown in the background while typing, and whether the preview is hidden, beside the text or alone. Ticks tasks off in the text. |
| `ViewModels/PreviewPictures` | Loading the pictures of the preview, a few at the same time, and remembering those from the internet |
| `ViewModels/CompareViewModel` | Two texts and their comparison, calculated in the background |
| `ViewModels/Attempt` | Carrying an error from a background thread back |
| `Views/DocumentDialogs` | Those questions as dialogs, and choosing files |
| `Views/DocumentTabs` | The tabs and their groups, with a menu for each |
| `Views/TabLookDialog` | Choosing the color and icon of a tab or group, and the name of a group |
| `Views/MainWindow` | Commands, menus, and what is visible |
| `Views/StatusBar` | Caret, language, line endings, encoding |
| `Views/FindBar`, `Views/FolderSearchPanel`, `Views/SearchControls` | The two searches, and the fields and buttons they share |
| `Views/MatchMarks` | The marks beside the scroll bar |
| `Views/FollowBar` | Offers to follow a log, and shows that it is followed |
| `Views/CompareSources`, `Views/ComparePage` | Choosing what to compare with, and both texts beside each other |
| `Views/MarkdownView`, `Views/MarkdownElements` | The preview, scrolling together with the text, and the elements it consists of |
| `Views/SettingsPage` | The settings that Slipway brings along |
| `Composition/UserSettings` | The settings of Slipway and the ones that only Tystie has |
| `Composition/LanguageChoices` | The languages that the user has chosen for files |
| `Composition/Services` | Everything that lives as long as the program |

## Decisions

- **WinUIEdit instead of Win32 Scintilla.** A child window would cover menus, notices and rounded corners. Measured
  with a debug build and a file of 100 MB: open in 1.1 s, the first letter in 54 ms, then every letter and every step
  of scrolling within one frame, saved in 0.3 s.
- **WinUIEdit is only downloaded, not referenced.** As a reference it asks for an old Windows App SDK. C++ projects
  need a `TargetFramework` for that, otherwise NuGet ignores `PackageDownload`.
- **The control gets its template before it is visible.** Without scroll bars it crashes when its text changes.
  Therefore documents wait until the window is loaded and give every editor its `XamlRoot`.
- **The control must hear about changes before they happen** (`SetModEventMask`), or input methods get wrong
  positions.
- **One control for each tab** keeps history, selection and scrolling. A new window, after a change of the language,
  shows the same Scintilla documents.
- **Asking instead of notifications for outside changes**, because those are unreliable on network drives.
- **Replacing a file breaks hard links.** Symbolic links are followed.
- **Restored tabs are loaded when they are looked at.** Until then they cannot be compared with others.
- **No wrapping above 4 MB.** It takes too long there. A notice says so.
- **A followed log is never kept open**, so that other programs can rename and delete it. That it was replaced shows
  in the 64 bytes before the last position. What was written right before that may be missed.
- **Tystie colors logs itself**, a piece at a time. The control only colors what it paints and stops in between when
  much is added quickly.
- **A comparison has as many lines on both sides**, with empty ones for the gaps. So both scroll together without
  calculating. Lines that exist only once are matched first. Up to 1000 lines without such a one get the shortest
  way, longer parts count as changed.
- **The colors behind the lines are elements above the editor**, because Scintilla has no place for them in a line.
  They are a shortcut for the mouse. The color can always be typed.
- **PCRE2 and md4c are compiled along, unchanged.** `external/` names their versions. PCRE2 runs without its JIT
  compiler. A pattern that needs too many attempts or too much memory ends with a message instead of a frozen window.
- **The preview consists of ordinary elements, not of a browser.** Known HTML tags become the same
  elements as Markdown, all others stay text, and scripts never run. Pictures are shown from the drive of the
  document, because even looking for one on another computer tells that computer something. Pictures from the
  internet are loaded only if the user turns that on, only over HTTPS, and not while an address is being typed.
  Links never start a program.
- **Ticking a task changes one byte of the text**, and only if the text is still the one that was read. The elements
  stay, so nothing jumps. A mouse needs Ctrl for it, because a plain click is often an accident. Headings can be
  tasks too, which GitHub does not know.
- **The icons for files are in `icons/files`.** Windows remembers icons by their path. If they look different one day,
  they need another folder.
- **The preview is built in moments of 12 ms**, and blocks that did not change keep their elements. Above 256 KB there
  is none: every block costs memory.
- **Code never looks up a brush by name.** It would get the color of Windows, although the window can be light while
  Windows is dark. Colors come from styles or from `SyntaxPalette`.
