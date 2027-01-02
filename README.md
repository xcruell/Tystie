<div align="center">

<img src="assets/icons/app/tystie.svg" width="112" alt="Tystie logo">

# Tystie

**A quick, good-looking text editor for Windows that takes care of your text.**

[![Release](https://img.shields.io/github/v/release/xcruell/Tystie?style=for-the-badge&color=3A9BF5)](https://github.com/xcruell/Tystie/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/xcruell/Tystie/total?style=for-the-badge&color=2CC9B5)](https://github.com/xcruell/Tystie/releases)
![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=for-the-badge)
![C++20](https://img.shields.io/badge/C%2B%2B-20-9A6BF5?style=for-the-badge)
[![License](https://img.shields.io/github/license/xcruell/Tystie?style=for-the-badge&color=F2793A)](LICENSE)

[**Download**](https://github.com/xcruell/Tystie/releases/latest) · [What it can do](#what-it-can-do) · [Screenshots](#screenshots) · [Build](#build-it-yourself) · [Translations](#translations)

<img src="docs/screenshots/code.png" width="900" alt="Python code in Tystie, with three tabs and small swatches beside the color codes">

</div>

Tystie is for everything that is too much for Notepad and too little for a whole development environment: notes, configs, logs, a script, a README. The one rule above all others is that your text does not get lost.

A tystie is a small black seabird with white patches on its wings and bright red feet.

> [!NOTE]
> Tystie is new. It is built carefully, but keep a copy of files that matter to you until it has proven itself.

## Install

Get the newest version from the [releases](https://github.com/xcruell/Tystie/releases/latest). There are two downloads with the same program inside:

- **`Tystie-<version>-x64.zip`** is the one I recommend. Unpack all of it and start `Tystie.exe`.
- **`Tystie-<version>-x64.exe`** is a single file. At the first start it unpacks itself to `%LOCALAPPDATA%\Programs\Tystie`, which a few virus scanners wrongly find suspicious. A newer one replaces the version there.

No administrator rights are needed. Tystie runs on 64-bit Windows 10 22H2 and Windows 11.

Tystie is not signed, so Windows may show a blue warning at the first start. **More info**, then **Run anyway** gets you past it.

To get rid of Tystie, turn off **Open with** in its settings if you use it, then delete its folder. Your settings are in `%APPDATA%\Tystie`, everything else it has stored in `%LOCALAPPDATA%\Tystie`.

## What it can do

### Keep your text safe

- Unsaved text comes back after a restart, a crash or a power cut
- Saving writes a complete new file first and only then replaces the old one
- If another program changes the file, Tystie notices and asks before it overwrites anything
- Encodings and line endings stay the way they were until you change them. If a character does not fit into the encoding, you are told

### Write and read

- Colors for more than 30 languages, matching the color style you picked
- Markdown with a preview beside the text that scrolls along, or the preview alone. It understands the HTML and the notices that are common on GitHub, copies code with a click, and ticks check boxes with Ctrl+click. Pictures from the internet stay out unless you turn them on
- Long lines go on below instead of running out of the window. They stay one line, also when you copy them. One click in the status bar turns that off
- Spaces, tabs and lines for the indentation can be made visible
- Swatches beside colors such as `#3A9BF5`. Click one to pick another color
- Files of 100 MB open in about a second

### Find things

- Find and replace, with marks beside the scroll bar
- The same in a whole folder. You see every match and choose which ones to replace
- Regular expressions, with `$1` or `${name}` in the new text
- Two files side by side, with the differences marked down to the exact place
- **Live log**: watch a log while it grows, with errors and warnings in color

### Keep things together

- Tabs can be put into groups with a name, a color and an icon of their own. Click the name to fold a group, and it is still there after a restart
- Windows can offer Tystie under **Open with** and as the default program for text files, with an icon for each kind. You turn that on in the settings

`Tystie.exe [--line <number>] <file> ...` opens files from the command line, in the window that is already open.

## Screenshots

| Markdown preview | Find in a folder |
|:---:|:---:|
| <img src="docs/screenshots/preview.png" alt="A Markdown file and its preview side by side in the light mode"> | <img src="docs/screenshots/find.png" alt="Matches of a regular expression in several files, each with a check box"> |

<details>
<summary><b>Logs</b></summary>
<br>
<img src="docs/screenshots/log.png" alt="A log with warnings in yellow and errors in red">
</details>

## Privacy

Tystie works offline. It asks GitHub for a new version only when you click **Check for updates**, and downloads it only after you confirm.

There is one more thing that you can turn on: **Load pictures from the internet**, in the settings under **Editor**. The preview of a Markdown file then loads its pictures over HTTPS from the servers they are on. These servers see your IP address and learn that somebody is looking at the picture. It is off until you change it.

There is no telemetry and no account. What you write stays on your computer.

## Build it yourself

You need Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools** and **Windows 11 SDK (10.0.26100)**.

```powershell
git clone --recurse-submodules https://github.com/xcruell/Tystie
cd Tystie
powershell -ExecutionPolicy Bypass -File run.ps1
```

Clone it with Git, because the source code downloads of GitHub leave out the submodule. If there is a folder `Slipway` beside the one of Tystie, the build uses that one instead. `test.ps1` runs the tests, and [docs/architecture.md](docs/architecture.md) explains how the code is organized.

## More from me

- [Skerry](https://github.com/xcruell/Skerry): a file manager with tabs, split view and a start page of your own
- [Calloo](https://github.com/xcruell/Calloo): a MIDI player with falling notes, for listening, practicing and editing

All three are built on [Slipway](https://github.com/xcruell/Slipway), which brings the window, the themes and the settings.

## Credits

Tystie stands on the shoulders of [Scintilla](https://www.scintilla.org), [WinUIEdit](https://github.com/BreeceW/WinUIEdit), [PCRE2](https://github.com/PCRE2Project/pcre2) and [md4c](https://github.com/mity/md4c). [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) lists everything with its license.

Tystie itself is under the [MIT license](LICENSE).

## Translations

Tystie comes in 22 languages: English, Chinese (simplified), Czech, Dutch, Finnish, French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese (Brazil), Romanian, Russian, Spanish, Swedish, Turkish, Ukrainian and Vietnamese.

**All of them were translated by AI, and no native speaker has read them yet.** Some sentences will sound odd, and some may be plain wrong.

If you spot something in your language, I would be glad about your help. [Open an issue](https://github.com/xcruell/Tystie/issues) with the better wording, or send a pull request if you prefer. Even a single word helps, and I will credit you here for it.

The texts are in [`src/Tystie.Core/Language`](src/Tystie.Core/Language), one file per language. The ones that all my programs share, such as the settings page, are in [Slipway](https://github.com/xcruell/Slipway/tree/main/src/Slipway.Core/Language).
