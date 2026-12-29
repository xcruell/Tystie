# "Edit with Tystie" in Skerry

What Tystie offers, so that Skerry can show an entry in its menu. The entry itself belongs to Skerry.

## Calling Tystie

```text
Tystie.exe [--line <number>] [--] <file> [<file> ...]
```

- `--line` applies to the first file and starts with 1. Everything after `--` is a file, even if it starts with `-`.
- Paths with spaces, umlauts and more than 260 characters work. Relative paths count from the current folder.
- If Tystie is running already, the files open there as tabs, and the second start ends at once.
- Files that cannot be opened are named in a notice in Tystie. The exit code says nothing about them.

## Which files

Every file can be opened. Skerry offers it for these endings, in any case:

`.txt` `.text` `.log` `.md` `.markdown` `.rst` `.adoc` `.tex` `.bib` `.srt` `.vtt` `.csv` `.tsv` `.diff`
`.patch` `.json` `.jsonc` `.json5` `.jsonl` `.mcmeta` `.xml` `.xaml` `.xsd` `.xsl` `.fxml` `.plist` `.yaml`
`.yml` `.toml` `.ini` `.cfg` `.conf` `.config` `.properties` `.env` `.reg` `.inf` `.editorconfig` `.gitignore`
`.gitattributes` `.gitconfig` `.gitmodules` `.dockerignore` `.npmrc` `.clang-format` `.clang-tidy` `.html`
`.htm` `.css` `.scss` `.sass` `.less` `.js` `.mjs` `.cjs` `.jsx` `.ts` `.tsx` `.vue` `.svelte` `.php` `.c`
`.h` `.cc` `.cpp` `.cxx` `.hh` `.hpp` `.hxx` `.inl` `.idl` `.rc` `.def` `.cs` `.fs` `.vb` `.java` `.kt` `.kts`
`.gradle` `.groovy` `.scala` `.py` `.pyw` `.rb` `.pl` `.lua` `.r` `.go` `.rs` `.swift` `.m` `.mm` `.dart`
`.zig` `.nim` `.ex` `.exs` `.erl` `.hs` `.clj` `.lisp` `.jl` `.asm` `.sh` `.bash` `.zsh` `.bat` `.cmd` `.ps1`
`.psm1` `.psd1` `.vbs` `.ahk` `.sql` `.graphql` `.proto` `.glsl` `.vert` `.frag` `.hlsl` `.fx` `.shader` `.gd`
`.cmake` `.mk` `.sln` `.vcxproj` `.csproj` `.props` `.targets` `.lock`

And for these names without an ending:

`license` `licence` `copying` `notice` `readme` `changelog` `authors` `contributors` `todo` `makefile`
`dockerfile` `gemfile` `rakefile` `jenkinsfile` `codeowners`

The list is in `Domain/FileTypes` of Skerry. Several selected files are passed in one call.

## Finding Tystie

Tystie writes its path for the current user, only if the user turns that on under "About Tystie" in the settings:

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\App Paths\Tystie.exe
    (Default) = full path of the program that the user starts
```

- No administrator rights are needed.
- Turning it off removes the key again. Nothing else is written.
- Without the key, Skerry looks for `%LOCALAPPDATA%\Programs\Tystie\Tystie.exe`, where the single program
  unpacks itself. The entry is only shown if one of these files exists.
- `ProgramRegistration` in Slipway does this, for all programs of the family.
