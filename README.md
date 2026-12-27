# Tystie

A text editor for Windows 10 and 11 that never loses text. It belongs to the family of
[Skerry](https://github.com/xcruell/Skerry) and is built on [Slipway](https://github.com/xcruell/Slipway).
A tystie is a small black seabird with white patches on its wings and red feet.

> **In development.** There is no release yet. Do not use it for files that you have no copy of.

## What works

- Tabs, recently used files, dragging files into the window
- Encodings are recognized: UTF-8, UTF-16 and the older ones of Windows. The status bar changes them.
- Line endings stay as they are, even if a file mixes them, until you convert them
- Saving writes a complete file beside the old one first. Characters that an encoding lacks are never lost silently.
- Changes by other programs are noticed. Nothing is overwritten without asking.
- Files of 100 MB open in about a second
- `Tystie.exe [--line <number>] <file> ...` opens files in the running window
- Themes, color styles, own shortcuts and 22 languages. All translations were made by AI.

Tystie does not use the network. Only a click on "Check for updates" asks GitHub.

## Building

You need Visual Studio 2026 with "WinUI application development" and "C++ WinUI app development tools".

```powershell
git clone --recurse-submodules https://github.com/xcruell/Tystie
cd Tystie
powershell -ExecutionPolicy Bypass -File run.ps1
```

`test.ps1` runs the tests. [docs/architecture.md](docs/architecture.md) explains the code.

## License

[MIT](LICENSE). [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) names the works of others, above all Scintilla
and WinUIEdit.
