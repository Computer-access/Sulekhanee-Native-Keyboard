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
| `build.cmd` | tables, unit tests, all DLLs (x64 + x86), smoke tests, settings program and Sulekhanee Editor (with its self-test) in `build\` |
| `build.cmd test` | tables and unit tests only |
| `run_from_source.cmd` | only Sulekhanee Editor: tables, its tests and self-test, then starts `build\SulekhaneeEditor.exe` (add a file name to open it; `--no-tests` to skip the tests) |
| `build.cmd KN HI` | only the listed languages |
| `build_installer.cmd` | `output\SulekhaneeNativeKeyboard-Setup-<version>.exe` |
| `clean.cmd` | deletes `build\`, `output\` and generated files |

Building does not install anything. To try the keyboards, run the installer.

## Where things are
| Path | Content |
|------|---------|
| `tools/languages.py` | **the list of languages**: ids, LANGIDs, names, GUIDs, version |
| `input/layouts/<id>.tsv` | **the keys of each keyboard**, one file per language (format in `input/layouts/README.md`) |
| `tools/layoutfile.py` | reads and writes those files; `python tools\layoutfile.py check` checks them |
| `tools/gen_tables.py` | writes everything in `generated/` and `docs/KEYBOARDS.html` |
| `src/engine/` | typing rule, pure C++17 (no Windows) |
| `src/tsf/` | the TSF text service (one DLL per language) |
| `src/settings/` | Sulekhanee Settings |
| `src/editor/` | Sulekhanee Editor (D34, D35): editor, old-font converters (Nudi / Baraha; Kruti Dev, Bamini, Bijoy in `legacy_more*`), .docx writer, encodings |
| `src/kbd/` | keyboard layout DLLs (MSKLC structures; tables in `generated/kbd_<id>.c`); `tests/kbd_check.c` reads a layout DLL (try it on Windows' own `kbdus.dll`) |
| `installer/` | universal NSIS installer, language-list script |
| `tests/` | unit, smoke and live tests |

## Changing the keys of a keyboard (before a build)
Every keyboard has its own file, `input\layouts\<id>.tsv` (`kn.tsv` Kannada, `sa.tsv`
Sanskrit, `hi.tsv` Hindi, `mr.tsv`, `kok.tsv`, `te.tsv`, `ta.tsv`, `ml.tsv`, `pa.tsv`,
`gu.tsv`, `bn.tsv`, `as.tsv`, `or.tsv`). The file holds exactly what every key types.
Change it, then run `build_all.cmd`; the tables, layout DLLs, key page
(`docs/KEYBOARDS.html`) and installer are made again from it. (Users can also change keys
without a build: Settings, Edit layout.)

A `.tsv` file is plain text (open it in Notepad, save as UTF-8). It has one section per
row of the keyboard (`[number row]`, `[top row]`, `[home row]`, `[bottom row]`,
`[other keys]`), then `[extension]` and `[settings]`. Each key line is
`key<Tab>alone<Tab>Shift<Tab>Caps Lock<Tab>Caps Lock+Shift`:

    k	ಕ	ಖ	ಕ್ಷ
    e	ಎ / ೆ	ಏ / ೇ
    .	.	>	।	॥

`ಎ / ೆ` is a vowel: the letter alone, the matra after a consonant. `nothing` = no letter;
`U+200C` = a character by its code. The Caps Lock columns may be left out.

To make a new keyboard from an existing one, copy its file and change the letters row by
row. `generated\missing_letters.txt` lists the letters of each script that no key types
yet. The full format: `input\layouts\README.md`.

`build.cmd` checks the files: a broken line stops the build with the file name and line
number. Record a layout change in `docs/DECISIONS.md` and `CHANGELOG.md`.

## Adding a language
1. Add a keyboard file `input/layouts/<id>.tsv` (copy the one of a similar script).
2. Add an entry to `tools/languages.py` with two new GUIDs (PowerShell:
   `[guid]::NewGuid()`); never change existing GUIDs.
3. Run `build.cmd`. The tables, DLL, settings entry, installer list row and key page are
   generated.

## Tests
- `build.cmd` runs the keyboard file tests (`tools/test_layouts.py`), the engine tests
  (`tests/engine_test.cpp`, all languages) and a COM smoke test for every DLL.
- On GitHub, the job "typing" installs the new installer and types real keys in an edit box, a
  RichEdit box, a plain window and windows that behave like Excel
  (`tests\typing_ci.ps1`, `tests\typing_test.cpp`), in Kannada and Sanskrit.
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
