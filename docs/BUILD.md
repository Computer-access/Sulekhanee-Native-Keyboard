# Building Sulekhanee Native Keyboard

## What you need (Windows 10/11)
| Tool | Where | Notes |
|------|-------|-------|
| MSYS2 | https://www.msys2.org | default folder `C:\msys64`, or set `MSYS2` to yours |
| MinGW-w64 GCC, 64- and 32-bit | in the MSYS2 shell: `pacman -S mingw-w64-x86_64-gcc mingw-w64-i686-gcc` | the 32-bit DLLs serve 32-bit apps |
| Python 3 | https://www.python.org | on `PATH` |
| NSIS 3 | https://nsis.sourceforge.io | only for the installer |

## Build
Open a command prompt in the project folder (or double-click the files):

| Command | Result |
|---------|--------|
| `build_all.cmd` | everything below, with a log in `build\build_all.log` |
| `build.cmd` | tables, unit tests, all DLLs (x64 + x86), smoke tests, settings program in `build\` |
| `build.cmd test` | tables and unit tests only |
| `build.cmd KN HI` | only the listed languages |
| `build_installer.cmd` | `output\SulekhaneeNativeKeyboard-Setup-<version>.exe` |
| `clean.cmd` | deletes `build\`, `output\` and generated files |

Building does not install anything. To try the keyboards, run the installer.

## Where things are
| Path | Content |
|------|---------|
| `tools/languages.py` | **the list of languages**: ids, LANGIDs, names, GUIDs, version |
| `input/Kannada.klc`, `input/Sanskrit.klc` | the developer's own layouts (UTF-16) |
| `input/layouts/*.tsv` | keyboard charts, one per script (format in `input/layouts/README.md`) |
| `tools/klc2table.py` | KLC parser and the Kannada/Sanskrit rules (DECISIONS D1-D11) |
| `tools/gen_tables.py` | writes everything in `generated/` and `docs/KEYBOARDS.html` |
| `src/engine/` | typing rule, pure C++17 (no Windows) |
| `src/tsf/` | the TSF text service (one DLL per language) |
| `src/settings/` | Sulekhanee Settings |
| `src/kbd/` | keyboard layout DLLs (MSKLC structures; tables in `generated/kbd_<id>.c`); `tests/kbd_check.c` reads a layout DLL (try it on Windows' own `kbdus.dll`) |
| `installer/` | universal NSIS installer, language-list script |
| `tests/` | unit, smoke and live tests |

## Changing the keys of a keyboard (before a build)
The letters of every key come from text files in `input\`. Change the file, then run
`build_all.cmd`; the tables, layout DLLs, key page (`docs/KEYBOARDS.html`) and installer
are made again from it. (Users can also change keys without a build: Settings, Edit layout.)

| Keyboard | File to change |
|---|---|
| Hindi, Marathi, Konkani | `input\layouts\dev.tsv` |
| Bengali, Assamese | `input\layouts\ben.tsv` |
| Punjabi | `input\layouts\gur.tsv` |
| Gujarati | `input\layouts\guj.tsv` |
| Odia | `input\layouts\ori.tsv` |
| Telugu / Tamil / Malayalam | `input\layouts\tel.tsv` / `tam.tsv` / `mal.tsv` |
| Kannada, Sanskrit | `input\Kannada.klc`, `input\Sanskrit.klc` (MSKLC can open them), plus the rules in `tools\klc2table.py` (`VOWELS`, `OVERRIDES`, `EXTRAS`, `EXT`) |

A `.tsv` file is plain text (open it in Notepad, save as UTF-8). Each line of `[keys]` is
`key<Tab>letter<Tab>Shift letter`, optionally followed by `<Tab>Caps Lock letter<Tab>Caps
Lock+Shift letter` (for rarely used characters; AltGr is not used); `-` means no letter.
Example from `dev.tsv`:

    X	ष	-
    OEM_PERIOD	।	>	.	॥

A vowel on the Caps Lock layer is a `[vowels]` line with shift `2` (Caps Lock) or `3`
(Caps Lock+Shift), for example `E	2	ऎ	ॆ`.

Key names: `A`..`Z`, `0`..`9`, `OEM_COMMA` (,) `OEM_PERIOD` (.) `OEM_2` (/) `OEM_1` (;)
`OEM_7` (') `OEM_4` ([) `OEM_6` (]) `OEM_5` (\) `OEM_3` (`) `OEM_MINUS` (-) `OEM_PLUS` (=).
Vowels (standalone letter and matra) are in `[vowels]`: `key<Tab>shift (0/1)<Tab>vowel<Tab>matra`.
The full format: `input\layouts\README.md`.

`build.cmd` checks the files: a letter on two keys, a missing vowel key or a broken line
stops the build with a message. Record a layout change in `docs/DECISIONS.md` and
`CHANGELOG.md`.

## Adding a language
1. Add a chart file `input/layouts/<script>.tsv` (or reuse one).
2. Add an entry to `tools/languages.py` with two new GUIDs (PowerShell:
   `[guid]::NewGuid()`); never change existing GUIDs.
3. Run `build.cmd`. The tables, DLL, settings entry, installer check box and key page are
   generated.

## Tests
- `build.cmd` runs the parser tests (`tools/test_klc2table.py`), the engine tests
  (`tests/engine_test.cpp`, all languages) and a COM smoke test for every DLL.
- Live tests type real keys and take over the keyboard and the foreground window; run
  them only when nobody uses the computer. They change nothing permanently.
  - `tests\nvda_check.ps1 -Product kn` - Edit, RichEdit and WPF boxes (installed keyboard
    needed; uses a per-user test registration, removed afterwards).
  - `tests\chrome_test.ps1 -Product kn` - real Chrome with a temporary profile.
  - `tests\word_test.ps1 -Product kn -OutputMode 0..3` - Word (uses the installed DLL;
    Office ignores per-user registrations).
  - If NVDA is running with log level "input/output", the scripts also print what NVDA said.

## Releases on GitHub
`.github/workflows/build.yml` builds everything on every push; a tag `v*` creates a
release with the installer. Code signing: see [SIGNING.md](SIGNING.md).
