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
| `Platform/LaunchRequest` | The command line |
| `Platform/InstalledFonts` | Whether a font exists |
| `Language/` | All texts, one file per language |

## Tystie.App

| Part | Responsible for |
|---|---|
| `Editor/EditorView` | The only class that talks to Scintilla. Text, history, caret. |
| `Editor/SyntaxPalette` | Turning a color style into the colors of the editor |
| `ViewModels/Document` | What one tab shows |
| `ViewModels/DocumentsViewModel` | Opening, saving, closing, and what happens when a file changes outside. Asks through `DocumentQuestions`. |
| `Views/DocumentDialogs` | Those questions as dialogs, and choosing files |
| `Views/MainWindow` | Commands, tabs, menus, and what is visible |
| `Views/StatusBar` | Caret, line endings, encoding |
| `Views/SettingsPage` | The settings that Slipway brings along |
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
