# Changelog

All notable changes to Sulekhanee Native Keyboard. Decisions D1-D38 are in
[docs/DECISIONS.md](docs/DECISIONS.md).

## 3.8.5 - unreleased
### Fixed
- **Sulekhanee Editor: Nudi / Baraha (ASCII) Kannada to Unicode** (D38). Letters that stayed
  as Latin letters now convert: halant and vowel signs on ಙ ಞ ಜ ಬ ಲ ಮ ಯ ಝ (ಜ್, ಮ್, ಙಾ,
  ಞೆ...), ಱ, ೞ, ೠ, the ಙ vattakshara, ೃ under a vattakshara (ಸ್ಕೃ), ು / ೂ of ಪ ಫ ವ after a
  vattakshara (ಪ್ಪು), and a À typed twice. Arkavattu goes before the whole conjunct
  (ಸಾಮರ್ಥ್ಯ, not ಸಾಮಥ್ರ್ಯ). Text copied through other programs (Greek mu, no-break
  spaces) converts too. Every consonant with every sign, vattakshara and arkavattu is tested.

## 3.7.1 - 2026-12-23
### Fixed
- **Alt+Shift sometimes chose a keyboard that types only vowel signs (matras) or English
  letters** (D36). A Sulekhanee language could also hold the bare Sulekhanee layout (named in
  English letters, "Sulekhanee Kannada") or "US"; Alt+Shift returns to the keyboard used last
  in a language, so it picked one of them now and then, in any app. The installer and
  Sulekhanee Settings now remove them, also from TSF's own list, and keep Sulekhanee as the
  language's keyboard. Sign out and sign in afterwards.
- In Chrome, Edge and apps built on them (the Claude app, WhatsApp, Telegram and others) a
  vowel typed right after Space, Enter or Tab could come out as a matra (ಕ ೇ instead of
  ಕ ಏ), depending on typing speed. These apps update their text a moment later; the
  keyboard now remembers that a word ended instead of asking the app (D37).
### Note
- If "Let me use a different keyboard for each app window" is ticked in Sulekhanee
  Settings (a Windows setting), Alt+Shift changes the language of the window you are in
  only; other windows keep their own language and new windows start with the default.
  Untick it to switch every window together.

## 3.7.0 - released in 3.7.1
### Added
- **Sulekhanee Editor** (Start menu, Sulekhanee Native Keyboard): a text editor for every
  Sulekhanee language, for screen reader users and sighted users (D34).
  - Its own keys and settings: F12 switches English and your language inside the editor,
    Ctrl+F12 goes through all 13 languages. It does not use or change the keyboards
    installed in Windows, and no key works outside its window.
  - Nudi / Baraha (ASCII / ANSI) Kannada to Unicode, for pasted text or a whole file.
  - Export to Word (.docx), print, Find / Replace, Go to, encodings, word count, zoom, font,
    word wrap, recent files, digits to 0-9 or to the language's digits.
  - Change the keyboard layout for the editor only: Language, Change the keyboard layout
    of this language.
  - Language shortcuts: Alt+1 to Alt+0 switch to a language, Alt+Minus goes to the next page
    of ten; choose the language of each shortcut (Language, Set up language shortcuts) (D35).
  - Language, Select language: every language in one submenu, with its shortcut.
  - The screen reader says the language when it changes: NVDA and JAWS directly when they
    run, otherwise through Windows (Narrator too).
  - Old fonts to Unicode: Kruti Dev / DevLys 010 (Hindi, Marathi, Sanskrit), Bamini
    (Tamil), Bijoy / SutonnyMJ (Bengali), besides Nudi / Baraha; Ctrl+Shift+U picks the
    font of the language in use.
  - `run_from_source.cmd` builds the editor, runs its tests and starts it.
  - Plain wording in the editor's menus, settings and spoken messages: "keyboard layout"
    for what a key types, "shortcut" for Alt+1 to Alt+0, "page" for each group of ten
    shortcuts, instead of "keys" and "set". The Kannada summary in the user manual is
    rewritten in everyday Kannada.

## 3.6.5 - released in 3.7.0
### Fixed
- Sulekhanee Settings no longer freezes while Windows reads or saves the language
  settings (this takes a few seconds). The window keeps responding, so a screen reader
  can still read it; OK, Apply and Edit layout wait until the work is done, and the
  status line says what is happening. Before, the window did not respond at all, and
  "Reading the current settings..." was never shown.
- A result message (Settings saved, or an error) that arrives while the window is in the
  background now waits until you come back to the window, and the taskbar button
  flashes. Before, it could stay hidden behind other windows and lock the settings window.
- Error messages from Windows are shown in the right characters (they were read as the
  wrong code page).
- Settings works when it is installed in a folder whose name has an apostrophe.
- Changelog: 3.6.0 to 3.6.4 were released together as 3.6.4 on 2026-12-09.

## 3.6.4 - 2026-12-09
### Fixed
- Pressing . twice gave no ॥ in Word, Notepad++, Edit and RichEdit boxes (Notebook
  Library and many other programs): the । was removed but the ॥ never arrived. The same
  happened to the x / Shift+X extension key there. The text that replaces the removed
  characters was sent as a Unicode keystroke, which such windows drop; it now follows
  the Backspace as an ordinary character. (Windows 11 Notepad was not affected.)
- Live tests: the full-stop key is typed correctly, and there are runs for । and ॥.

## 3.6.3 - released in 3.6.4
### Changed (D33)
- Kannada: ` and ' type curly quotes ‘ “ ’ ” (as Sanskrit); the plain ` ~ ' " are on
  Caps Lock of the same keys. Sanskrit: plain ' " on Caps Lock+', ` on Caps Lock+Shift+`.
- Sanskrit: the a key types the avagraha also right after आ and its sign ा.
### Fixed
- `build.cmd` stopped with a failed test after the Kannada quote keys were changed (the
  test still expected the old ` key).

## 3.6.2 - released in 3.6.4
### Changed (D32)
- Sanskrit, Hindi, Marathi, Konkani, and also Bengali, Assamese, Odia and Punjabi (their
  . key types । too): the . key types । and, pressed again right after it, turns it into ॥. Sanskrit: Shift+. now types > (it typed ॥); ॥ is also on
  Caps Lock+Shift+. and the full stop on Caps Lock+.
### Added
- Keyboard files: a `[combinations]` section (a key pressed right after given characters
  replaces them), read by the typing engine.

## 3.6.1 - released in 3.6.4
### Changed (D31)
- Sanskrit: Shift+X types the nukta ़ (x = ष, Shift+X = ़); the vowel ऌ / ॢ moved to
  Shift+Z. The \ key types ॐ; ZWJ moved to Caps Lock+\, the backslash to
  Caps Lock+Shift+/. ` and ' type curly quotes ‘ “ ’ ”; virama + ZWNJ moved to Caps Lock+`.
- Hindi, Marathi, Konkani: the \ key types ॐ (it was on Caps Lock+Shift+O); the backslash
  moved to Caps Lock+\, | stays on Shift+\.
- Keyboard files: clearer comments at the top; `python tools\layoutfile.py format`
  writes them in the standard form.

## 3.6.0 - released in 3.6.4
### Changed
- Installer: the keyboards are a list with check boxes on each page instead of 13 check
  boxes in two columns: arrow keys move, Space ticks, a row says "installed" for an
  installed keyboard; buttons Tick all and Untick all. The Alt+Shift page lists only the
  keyboards being installed (D30).
- Every keyboard has its own file `input/layouts/<id>.tsv` in one format, with a section
  per keyboard row; it holds exactly what every key types (D29). Kannada and Sanskrit no
  longer come from KLC files; Hindi, Marathi and Konkani (and Bengali and Assamese) no
  longer share a file. The keys typed are the same as in 3.5.3.
### Added
- `generated/missing_letters.txt`: letters of each script that no key types.
- `python tools\layoutfile.py check` checks the keyboard files.
### Removed
- `input/Kannada.klc`, `input/Sanskrit.klc`, `tools/klc2table.py`, `tools/capslayer.py`
  and the shared chart files.

## 3.5.3 - 2026-12-06
The release V3.5.2 was published with files that still said 3.5.1; 3.5.3 has the same
changes with one version everywhere. A release build now stops when the tag and the
version in `tools/languages.py` differ.

### Added
- Silent installation for administrators and the Microsoft Store: `/S` installs every
  keyboard (keyboards already installed stay), `/LANGS=kn,sa` installs only the listed
  ones, `/LIST=kn` sets which keyboards are in the language list.
- Every program file (keyboard DLLs, text service DLLs, Settings, installer) carries the
  same product name and version, as code signing requires.
### Documents
- README: code signing policy (SignPath Foundation) and privacy policy.

## 3.5.0 - 2026-12-02
### Changed
- No keyboard uses AltGr or Ctrl for letters any more (they clash with shortcuts of other
  programs, D28). Kannada and Sanskrit: the AltGr and Ctrl letters moved to the Caps Lock
  layer of the same key where it was free (for example Kannada Caps Lock+r ಱ, Caps Lock+k
  ಕ್ಷ, Caps Lock+. । and Caps Lock+Shift+. ॥; Sanskrit Caps Lock+Shift+j ज्ञ). A vowel with
  its matra (ೠ/ೄ, ೡ/ೣ, ಌ/ೢ, ॡ/ॣ) is one Caps Lock vowel: the vowel alone, the matra after
  a consonant.
### Added
- Rare letters from the Unicode charts that no key typed yet are on free Caps Lock places
  of every keyboard, on the key of the first letter of their Unicode name (for example
  Hindi Caps Lock+g ॻ, Caps Lock+z ॹ; Malayalam chillu letters; Kannada ೜ ಄). The key page
  (KEYBOARDS.html) lists them; `generated/caps_layer_report.txt` lists every move.

## 3.0.0 - 2026-12-02
### Changed
- Sulekhanee Settings: **My keys** is now called **Edit layout**, with shorter, plainer wording.
- Hindi, Marathi, Konkani (D26): x = ष, z = ञ, / = ङ; the nukta key is Shift+X (as in
  Kannada). `.` types the danda । in Hindi, Marathi, Konkani, Bengali, Assamese, Odia and
  Punjabi. Shift+, and Shift+. type < and > in Hindi, Marathi, Konkani.
- Caps Lock layer for rarely used characters (D27), instead of AltGr: full stop and ॥
  on the `.` key, / on the `/` key, ऎ ऒ on e and o (Hindi, Marathi, Konkani), @ ^ & * on
  Shift+2/6/7/8. The eleven chart keyboards no longer use AltGr.
- The chart files are in `input/layouts/`; the reference material's name is no longer
  used in the project.
- docs/BUILD.md explains which file to change for each keyboard before a build.
### Fixed
- When a language already had another keyboard (for example Windows' Kannada InScript),
  Alt+Shift could still pick that one. Installing (and adding a keyboard in Sulekhanee
  Settings) now makes Sulekhanee the language's default keyboard in Windows (D25). The
  other keyboard stays available with Ctrl+Shift or Win+Space.
- The installer asked every time whether to remove keyboards that were not installed any
  more. Removing a keyboard left an empty registry key (TSF), and the installer and
  Sulekhanee Settings counted that as installed. They now check the keyboard itself, the
  key is removed together with the keyboard, and old empty keys are cleaned up.

## 2.6.0 - 2026-12-01
### Added
- **My keys** (D21) in Sulekhanee Settings: change what any key types (also vowels with
  their matra), per language, without rebuilding. Saved in a small text file that can be
  copied to another computer.
### Fixed
- Ctrl+Shift listed two keyboards for a language (for example Kannada): "ಕನ್ನಡ ಸುಲೇಖನೀ(India)"
  and one with an English name that typed only matras, which Alt+Shift often chose (D22).
  It was the bare keyboard layout, listed because 2.5.0 set it as the language's base
  layout. The base layout stays as Windows sets it; installing 2.6.0 repairs it for every
  language. Sign out once afterwards.
- A vowel at the start of a word could come out as the matra when an app refused the
  text service's edit or had no usable text context (D18).
- In windows that are not Edit/RichEdit controls a vowel after a consonant came out as
  the standalone vowel (ಕಎ instead of ಕೆ): the letters typed by the layout were not
  remembered (D18).
### Changed
- Screen readers (D19): a matra after a consonant (and the Kannada nukta) is typed by the
  keyboard layout as a real keystroke, so NVDA speaks it once, also in the Windows 11
  Notepad.
- Kannada (D20): nukta on Shift+X as in KaGaPa Nudi (after a consonant; after ೃ it gives
  ೄ). ಌ and ೢ moved to AltGr+Z and Shift+AltGr+Z.
- Installing again removes the keyboards you do not tick. At the start only the keyboards
  in your Alt+Shift list are ticked, and the installer names the keyboards it will remove
  and asks you to confirm. Partly installed keyboards are found and removed too.

## 2.5.0 - 2026-11-30
### Added
- Eleven more keyboards from the reference keyboard charts (D14): Hindi, Marathi, Konkani,
  Telugu, Tamil, Malayalam, Punjabi, Gujarati, Bengali, Assamese, Odia. Same typing rule:
  one key gives the standalone vowel or, after a consonant, the matra.
- The `x` extension key: nukta after a consonant, and the chart's combinations
  (for example Malayalam ര x = റ, Tamil ந x = ன).
- **Sulekhanee Settings**: language list, switching hotkeys, a different keyboard per
  app window, default keyboard, and the way typed text is sent (for screen readers).
- One universal, accessible installer: ordinary check boxes for the languages, installs
  and removes keyboards, Start-menu entries, user manual.
- Installer page **Alt+Shift list**: choose which installed keyboards Alt+Shift and
  Win+Space switch to (also in Sulekhanee Settings). The list is saved in one step.
- GitHub layout: GPL-3.0 licence, README, build instructions, user manual, CI workflow
  that builds everything, optional free code signing (SignPath Foundation).
- **MSKLC-style keyboard layout DLLs** (`kbdsul<id>.dll`, 64-bit, WOW64 and 32-bit),
  generated from the same tables (D16). The layout types every key except the vowel keys
  and `x`, as an MSKLC keyboard does; the text service only applies the vowel rule. So
  typing also works in password fields and sandboxed apps, and in the Start menu NVDA
  speaks the real letter instead of the English one.
### Changed
- Kannada keys from the developer's chart (D17): Shift+F visible halant, Shift+Z ಙ,
  / back to punctuation; ೠ ೄ ೡ ೣ and nukta on AltGr. As in KaGaPa Nudi: ` ~ plain,
  Shift+6 = ^, Shift+7 = & (no avagraha key; `a` after ಎ ಏ ಒ ಓ gives ಽ).
- New name **Sulekhanee Native Keyboard**; each keyboard is named in its own script,
  for example ಕನ್ನಡ ಸುಲೇಖನೀ(India) (D13). DLLs are `SULEKHANEE_<ID>64/32.dll`.
- Microsoft Word gets typed text as character messages, so NVDA speaks each letter and
  Space once and no longer repeats the word after Space (D12).
- All languages come from one list (`tools/languages.py`); tables, product headers,
  installer parts and build list are generated from it.
- Build: shared code compiled once; all 26 DLLs in about one minute.
### Removed
- The per-language installers and the old Sulekhani files (the installer removes them).

## 0.1.5 - 2026-11-26
- Chrome, Edge and Electron apps get typed text as WM_CHAR: NVDA speaks every letter there.
- D11: a vowel key gives the matra whenever a consonant is before the caret, also after
  a click or arrow keys (the text before the caret is read from the document or the
  edit control).
- Live test scripts for Chrome (temporary profile) and for Edit / RichEdit / WPF.

## 0.1.4 - 2026-11-26
- Screen readers in document-based apps (WPF and similar): text is written as one TSF
  composition per word, so NVDA speaks the typed letters. Backspace inside the word is
  handled by the keyboard.

## 0.1.3 - 2026-11-26
- D10: Shift+R, Shift+F and Shift+X are vowel keys (vocalic R, RR, L).
- D8/D9: no character on two keys in Kannada or Sanskrit; Z = ಞ / ञ, Shift+Z = nukta;
  freed places hold ಱ ೞ ೝ ೱ ೲ ಁ । ॥ and the Devanagari equivalents; Sanskrit
  Shift+E / Shift+O = ऎ / ऒ.
- The context type is taken from TSF (transitory), so the first letter of a word is
  handled correctly in document-based apps.

## 0.1.2 - 2026-11-26
- D3 corrected: Shift+V = ಔ/ೌ, Shift+Y = ಐ/ೈ (also Sanskrit).
- D6: the old standalone-vowel keys of the KLC (`;` `'` `[` `]`, Shift+`,` Shift+`.`)
  type punctuation again.
- D7: Space goes to the app as a real key (screen readers speak "space").
- Installers are written to `output\`.
- Fixed: one Backspace could be counted twice; the language-list script did not find
  Sanskrit stored as `sa-Deva`.
- The old KLC keyboards were removed from the developer's language list.

## 0.1.1 - 2026-11-26
- Fixed: after a consonant, vowel keys gave the standalone vowel in Notepad-style apps
  (the TSF context is empty there after every key). The keyboard now remembers what it
  typed; clicks and navigation keys clear that memory.
- Live typing tests (Edit, RichEdit, WPF) with a per-user test registration.

## 0.1.0 - 2026-11-26
- First version: Kannada and Sanskrit TSF keyboards for Windows 10/11, 64- and 32-bit,
  built from the developer's KLC layouts with the matra rule (D1-D5), NSIS installers,
  automatic Alt+Shift (language list) setup.
