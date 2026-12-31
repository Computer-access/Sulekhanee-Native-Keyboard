# Decisions (developer-confirmed)

Layout and behaviour decisions of Sulekhanee Native Keyboard, in the order they
were made. Later decisions override earlier ones (noted where they do). The code
refers to them as D1, D2, ...

## D1. Vowel mapping (Devanagari side; Sanskrit product, and Kannada where it shares keys)
(Shift+E / Shift+O later changed by D9.)
Unshifted = standalone vowel. Shifted = standalone vowel. Matra is produced after a consonant.

| Key | Standalone vowel | Matra after consonant |
|-----|------------------|-----------------------|
| a   | अ                | (inherent a, nothing) |
| A   | आ                | ा                     |
| i   | इ                | ि                     |
| I   | ई                | ी                     |
| u   | उ                | ु                     |
| U   | ऊ                | ू                     |
| e   | ए                | े                     |
| E   | ऐ                | ै                     |
| o   | ओ                | ो                     |
| O   | औ                | ौ                     |

Matra column is the standard Devanagari sign for each vowel. Developer to confirm the matra column.

## D1a. Matra column confirmed as listed above (no change).

## D2. Avagraha rule
- If key `a` is pressed immediately after the standalone vowel ए or ओ, the output is ऽ (U+093D) instead of अ.
- Confirmed: applies both after the standalone ए/ओ and after their matra forms (े, ो), so ठे + a = ठऽ.
- Scope is 'previous output character is ए/ओ or its matra'. Applies to Devanagari (Sanskrit product). Kannada avagraha is not decided.

## D3. Shift+V and Shift+Y (corrected by the developer 2026-11-26)
- Unshifted `v` = ವ / व and `y` = ಯ / य (consonants, unchanged).
- Shift+V = ಔ standalone, ೌ after a consonant. Shift+Y = ಐ standalone, ೈ after a consonant.
- Sanskrit the same: Shift+V = औ / ौ, Shift+Y = ऐ / ै.
- (The first version of this note had V and Y swapped; this is the developer's correction.)

## D4. Kannada vowel mapping (replaces the Devanagari column for Kannada)
Kannada has short/long pairs for e and o, so the Devanagari O=औ rule does not apply.

| Key     | Standalone | Matra after consonant |
|---------|------------|-----------------------|
| a       | ಅ          | (inherent a, nothing) |
| A       | ಆ          | ಾ                     |
| i       | ಇ          | ಿ                     |
| I       | ಈ          | ೀ                     |
| u       | ಉ          | ು                     |
| U       | ಊ          | ೂ                     |
| e       | ಎ          | ೆ                     |
| E       | ಏ          | ೇ                     |
| o       | ಒ          | ೊ                     |
| O       | ಓ          | ೋ                     |
| V (Shift+v) | ಔ      | ೌ                     |
| Y (Shift+y) | ಐ      | ೈ                     |

- Unshifted v = ವ, unshifted y = ಯ (consonants, unchanged).
- Avagraha for Kannada: see D5.
- The current Kannada.klc places ಏ, ಐ, ಔ on other keys (`,` `.` `]`). These must be moved to match D4 when the layout is regenerated.


## D5. Kannada avagraha (mirrors D2, extended for Sanskrit words)
- Key `a` pressed immediately after standalone ಎ, ಏ, ಒ or ಓ, or after their matra forms (ೆ, ೇ, ೊ, ೋ), outputs ಽ (U+0CBD) instead of ಅ.
- Examples: ಎ + a = ಎಽ; ಕೆ + a = ಕೆಽ; ಏ + a = ಏಽ; ಕೋ + a = ಕೋಽ.
- Reason: Sanskrit has only long e and o (ए, ओ). When Sanskrit words are written in Kannada script, the long forms ಏ and ಓ are needed, so avagraha must follow them too.
- Short ಎ and ಒ are included for Kannada words, matching D2.

## D6. Old standalone-vowel keys removed (developer 2026-11-26)
Vowels come only from the vowel keys (D1/D4). The old KLC vowel keys type plain punctuation:

| Key | Kannada before | Sanskrit before | Now |
|-----|----------------|-----------------|-----|
| `;` / Shift | ಇ / ಈ | इ / ई | `;` / `:` |
| `'` / Shift | ಉ / ಊ | उ / ऊ | `'` / `"` |
| `[` / Shift | ಒ / ಓ | (ऋ / { kept) | Kannada: `[` / `{` |
| `]` / Shift | ಔ / nukta | (ॠ / } kept) | Kannada: `]` / `}` |
| Shift+`,` | ಏ | ओ | `<` |
| Shift+`.` | ಐ | (॥ kept) | Kannada: `>` |

Sanskrit `[` `]` also became `[ {` `] }` (ऋ ॠ moved, see D8).

## D8. No character on two keys; missing characters added (developer 2026-11-26)
Checked by `tools/test_klc2table.py` for both products. Same layout in both scripts:

| Key | Kannada | Sanskrit |
|-----|---------|----------|
| Z / Shift+Z | ಞ / nukta ಼ | ञ / nukta ़ |
| Shift+X | ಌ | ऌ |
| Shift+F | ಋ (KLC) | ऋ (was ॄ) |
| AltGr+R / Shift+AltGr+R | ಱ / ೄ | ऱ / ॄ |
| AltGr+F / Shift+AltGr+F | ೠ / ೡ | ॠ / ॡ |
| AltGr+L / Shift+AltGr+L | ೞ / ೢ | ऴ / ॢ |
| AltGr+H / Shift+AltGr+H | ೱ / ೲ | ᳵ / ᳶ |
| AltGr+M | ಁ | (ँ stays on Shift+6) |
| AltGr+N | ೝ | ऩ (KLC) |
| AltGr+. / Shift+AltGr+. | । / ॥ | (। ॥ stay on . and Shift+.) |
| Shift+` | ್ + ZWNJ (KLC) | ् + ZWNJ (nukta moved to Shift+Z) |

## D10. Vocalic R, RR, L are vowel keys (developer 2026-11-26)
Standalone vowel when alone, matra after a consonant (same rule as D1/D4):

| Key | Kannada | Sanskrit |
|-----|---------|----------|
| Shift+R | ಋ / ೃ | ऋ / ृ |
| Shift+F | ೠ / ೄ | ॠ / ॄ |
| Shift+X | ಌ / ೢ | ऌ / ॢ |
| AltGr+F / Shift+AltGr+F | ೡ / ೣ | ॡ / ॣ |

This replaces the D8 rows for Shift+F, AltGr+F, Shift+AltGr+R (now free) and
Shift+AltGr+L (now free).

## D11. Matra whenever a consonant is before the caret (developer 2026-11-26)
A vowel key gives the matra whenever the character directly before the caret is a
consonant - also after a mouse click or arrow keys. (Replaces the first rule "consonant
produced in this session".) Where the text before the caret cannot be read (IMM32 apps
other than Edit/RichEdit controls), the service uses its memory of what it typed.

## D12. Screen readers: how typed text reaches the app
Typed characters must be announced in every app, once, and Space must be "space":
- IMM32 apps (most Win32 programs): plain TSF insertion; the app receives WM_CHAR.
- Chromium (Chrome, Edge, Electron; window class `Chrome_*`): posted WM_CHAR.
- Microsoft Word (`_WwG`): posted WM_CHAR (0.2.0). With a composition NVDA repeated
  the word at Space and said the word instead of "space" (developer's report).
- Other document-based apps (WPF, ...): one TSF composition per word.
- The user can force one way in Sulekhanee Settings ("Typed text is sent to apps as").

## D13. Name (developer 2026-11-30)
The product is **Sulekhanee Native Keyboard**. Each keyboard shows its language name
in its own script, for example `ಕನ್ನಡ ಸುಲೇಖನೀ(India)`, `संस्कृतं सुलेखनी(India)`.
DLLs: `SULEKHANEE_<ID>64.dll` / `SULEKHANEE_<ID>32.dll`. CLSIDs of Kannada and
Sanskrit stay as in 0.1.x, so existing settings keep working.

## D14. More languages from the reference charts (developer 2026-11-30)
Hindi, Marathi, Konkani, Telugu, Tamil, Malayalam, Punjabi, Gujarati, Bengali, Assamese
and Odia follow the reference keyboard charts the developer gave, transcribed
in `input/layouts/`. Kannada and Sanskrit keep the developer's own layouts (D1-D11).
- Same typing rule: one key gives the standalone vowel or, after a consonant, the matra.
- `x` (unshifted) is the extension key: after a consonant it adds the nukta (where
  the script has one); after the letters listed in the chart file it replaces them
  (for example Malayalam ര x = റ, Tamil ந x = ன, Telugu చ x = ౘ, Devanagari ऋ x = ॠ).
- Shift+2 = ₹, Shift+6 = ZWNJ, Shift+7 = ZWJ, Shift+8 = candrabindu (chart); the ASCII
  @ ^ & * stay on AltGr+2/6/7/8.
- ` and ' stay ASCII (the chart shows curly quotes; plain quotes match the Kannada layout).
- Places that need a native reader's check: `docs/CHART_REVIEW.md`.

## D16. MSKLC behaviour: a real keyboard layout under the text service (developer 2026-11-30)
"Bring the behaviour of the MSKLC DLL, so the keyboard works anywhere and in future
Windows versions." Each language now also has a keyboard layout DLL `kbdsul<id>.dll`
(generated from the same tables, MSKLC structures, no imports), registered as
`HKLM\SYSTEM\CurrentControlSet\Control\Keyboard Layouts\<KLID>` and set as the text
service's substitute layout. With it:
- every key except the vowel keys and `x` is typed by the layout, like an MSKLC keyboard:
  works in every app, password field and sandboxed app, and screen readers hear the real
  letter (NVDA's guess in the Start menu used the US layout and said "k" before "ಕ");
- vowel keys give the matra in the layout (the original KLC); the text service turns them
  into the standalone vowel where no consonant is before the caret (D11), adds the
  avagraha (D2/D5) and handles `x` (D14);
- where the text service is off, the layout alone still types (vowel keys = matra).
KLIDs a501044b ... a50d0448, Layout Ids 0a51 ... 0a5d (tools/languages.py); never change.

## D17. Kannada keys from the developer's chart (2026-11-30)
Chart: vowels a A i I u U R e E Y o O V; consonants as before; f = ottakshara (joining
virama), F = visible halant, M = ಂ, H = ಃ, z = ಞ, Z = ಙ. Changes:

| Key | Before | Now |
|-----|--------|-----|
| Shift+F | ೠ / ೄ (D10) | ್ + ZWNJ (halant that does not join) |
| Shift+Z | nukta | ಙ |
| / | ಙ | / (and Shift = ?) |
| ` and ~ | ZWJ+virama / virama+ZWNJ | ` and ~ (plain ASCII, as in KaGaPa Nudi) |
| Shift+6 | & | ^ (as in KaGaPa Nudi) |
| Shift+7 | ಽ | & (as in KaGaPa Nudi; avagraha comes from `a` after ಎ ಏ ಒ ಓ, D5) |
| AltGr+F / Shift+AltGr+F | ೡ / ೣ | ೠ / ೄ (provisional) |
| AltGr+X / Shift+AltGr+X | - | ೡ / ೣ (provisional) |
| AltGr+Z | - | nukta (provisional) |

The letters for ` ~ Shift+6 Shift+7 come from KaGaPa's Nudi layout (Nudi.keylayout in
Nudi_Mac_OS.zip from kagapa.in, read 2026-11-30): there ` ~ are ASCII, Shift+6 = ^,
Shift+7 = &.

## D18. No "US" under the language, no matra from the layout (2026-12-01)
Developer's report: Alt+Shift sometimes gave "Kannada US"; a vowel at the start of a
word sometimes came out as the matra (ಏಕ typed as ೇಕ). MSKLC keyboards never do this.
Causes found:
- The sign-in screen uses `HKU\.DEFAULT\Keyboard Layout`, where Windows maps a language
  that has only a text service to US (`0000044b = 00000409`). The layouts it loads stay
  loaded after sign-in, so the session had both FA51044B (Sulekhanee) and 0409044B (US)
  for Kannada. The installer now writes the Sulekhanee KLID there too (and restores US
  on removal). Takes effect at the next sign-in.
- The layout types the matra for a vowel key (D16). Whenever the text service let a vowel
  key through - edit session refused by a busy app, writing failed, a window without a
  usable TSF context - the layout's matra appeared. Now, while our layout is active, the
  text service never lets a vowel key or `x` through: if TSF cannot write, it decides
  from the Edit/RichEdit text or its memory and posts the character as WM_CHAR.
  Fields where TSF disables the keyboard (TSF's own flag) still get the layout alone.
- Live test (2026-12-01, plain window that only receives WM_CHAR): TSF does not call the
  key sink's OnKeyDown for keys our layout types, so the text service never remembered a
  consonant and gave ಕಎ for k e. Those keys are now recorded in the message hook (every
  key-down passes there exactly once). Edit, RichEdit, plain window and WPF all pass.

## D22. The base layout stays Windows' placeholder (2026-12-01; replaces the base-layout parts of D16 and D18)
Developer's report: in Notepad, Ctrl+Shift shows two Kannada keyboards - "ಕನ್ನಡ ಸುಲೇಖನೀ(India)"
and one named in English; Alt+Shift often picks the English one, which types only matras.
Found (TSF profile list, tool in the session scratchpad): the English one is the HKL
FA51044B as a keyboard of its own ("enabled"), because `HKCU\Keyboard Layout\Substitutes`
mapped 0000044b to a501044b (D16). With Windows' own value 00000409 the placeholder HKL
0409044B is loaded but not enabled, so it is not listed. TSF knows FA51044B as the text
service's substitute layout either way (GetSubstituteKeyboardLayout), so the text service
still runs on the Sulekhanee layout.
Now: nothing writes a Sulekhanee KLID into Substitutes (HKCU or the sign-in screen's
HKU\.DEFAULT); installer, langlist.ps1 and Settings set such an entry back to 00000409.
Takes effect at the next sign-in.

## D38. Nudi / Baraha to Unicode: what did not convert (developer 2026-12-25)
The developer asked (in Kannada) that the editor convert ASCII Kannada correctly and clearly,
tested with every kind of character. The converter (D34, a port of ASCII2Unicode) was run on
671 Nudi syllables, every byte 0x21-0xFF alone and after a consonant, and 20,000 random
words built from consonants, signs, vattaksharas and arkavattu. Fixed:
- A halant or vowel sign glyph (ï Á Â É Ë) after a consonant whose full form has no stem in
  the table stayed as a Latin letter: ಙ್ ಞ್ ಜ್ ಬ್ ಲ್ ಮ್ ಯ್ ಝ್, ಙಾ ಙಿ ಙೆ ಙೊ ಙೌ, ಞಾ ಞೆ...
  Such a glyph is now the sign itself; a stray À after a consonant or sign adds nothing.
- À typed twice or after É (ÀÀ, ÉÉ, ÉÀ: ಯೆ written AiÉÀÄ, ಗೆ written UÉÀ) left a À.
- ಙ vattakshara Ð; ಱ (¾õ, ¾) and ೞ (¿õ, ¿); ೠ (IÆ, as ಋ is IÄ).
- ø (ೃ under a vattakshara: ಸ್ಕೃ); Å and Ç (u and uu of ಪ ಫ ವ) after a vattakshara (ಪ್ಪು).
- Arkavattu after a consonant with vattaksharas went before the last consonant only
  (ಥ್ರ್ಯ); now before the whole conjunct (ಸಾಮರ್ಥ್ಯ, ಕಾರ್ಯ, ರ್ಮ್ಯಾ). Also in ASCII2Unicode.
- Text from other programs: Greek mu (U+03BC, what Unicode compatibility folding makes of
  µ) is read as µ (ಷ); a no-break space separates words like a space.
- Tests (`tests/editor_test.cpp`): each case above, and every consonant with halant, aa, u,
  uu, vocalic r, anusvara, visarga, all 35 vattaksharas and arkavattu. The four old-font
  converters were also run on random text with address and undefined-behaviour checks.
- Not changed: English words in the converted text are read as Nudi too (the same letters);
  convert a selection when the text mixes English and Nudi.
Version 3.8.5 (developer's choice).

## D37. Space, Enter and Tab leave a known word boundary (2026-12-14)
Developer's report: after Alt+Shift, in some apps a vowel at the start of a word still
comes out as the matra. Cause found: Space, Enter and Tab are typed by the app itself; the
text service then forgot what was before the caret and, in Chromium apps (Chrome, Edge,
Electron apps such as the Claude app, WhatsApp, Telegram), read the app's TSF document,
which Chromium updates a little later - right after Space it could still end with the
consonant before the Space, so the next vowel key wrote the matra (ಕ ೇ for ಕ ಏ). It depended
on typing speed. Now these three keys leave "a word boundary is before the caret" in the
text service's memory, which is used before the document in Chromium and IMM32 apps.
Documents that are read directly (WPF, Word, Windows 11 Notepad) are not changed.
Also found: "Let me use a different keyboard for each app window" (Windows setting, also in
Sulekhanee Settings) makes Alt+Shift change the language of the current window only; every
other window keeps its own language, and new windows start with the default one.

## D39. Excel: what was typed on the sheet counts in the cell editor (developer 2026-12-30)
Developer's report (in Kannada): in Excel, on moving to a cell and typing a word, only the
first vowel comes as the standalone vowel: ಕಾಡು typed as k, Shift+A... gives ಕಆಡು. The same in
Sanskrit. (D38 is the editor's font converter, PR #6.)
- Cause: a selected cell is not being edited yet. The sheet is one window (class `EXCEL7`);
  the first character opens the cell editor, another window (`EXCEL6`, or the formula bar
  `EXCEL<` when editing in cells is off), and the focus moves there with the character. The
  text service forgets everything at a focus change (R3.3), so the consonant was gone when
  the vowel key came. From the second letter on, everything is typed in the editor window.
- Now what was typed on an `EXCEL7` window is kept over the focus change until the next
  key. If that key comes to an Excel window under the same main window, the memory goes on
  there. Arrows, Enter, Tab, Escape, shortcuts and clicks forget it, as everywhere, so a
  vowel at the start of the next cell stays a standalone vowel. No other app is changed.
- It also repairs the `a` key after the first consonant (it wrote ಅ), the avagraha after a
  first ಎ / ए, the nukta and the double danda as the second key of a cell.
- Tests: `tests/typing_test.cpp` cells / bar, windows with Excel's class names that behave
  like it, typed into with real keys on GitHub's Windows (job "typing"). Before the change
  they gave ಕಆಡು and कआडु. Both ways of typing are tested: the text service alone, and with the
  Sulekhanee layout typing the consonants (D16, D19). Real Excel is not on that computer:
  TODO-VERIFY.

## D36. Stray keyboards in a Sulekhanee language are removed (developer 2026-12-15)
Developer's report (in Kannada): Alt+Shift does not choose the keyboard reliably, and even
when it does, matras come where a standalone vowel should, in any app (Notepad, edit boxes).
After Alt+Shift NVDA says sometimes "ಕನ್ನಡ ಸುಲೇಖನೀ" in Kannada letters, sometimes the name in
English letters, sometimes with "US"; it works sometimes and not other times.
- Not the vowel rule: the engine gives the standalone vowel at the start, after space, new
  line, punctuation, digits, vowels, matras, anusvara and virama, and the matra only after a
  consonant (or consonant + nukta); now tested for every such case (`VowelContexts` in
  `tests/engine_test.cpp`). Not PR #3 / #4 either (they changed only the editor).
- The three names are three keyboards of the same language: the text service (named in the
  script, the only one with the vowel rule), the bare layout `kbdsul<id>.dll` (Layout Text
  "Sulekhanee Kannada", vowel keys = matras, D16) and the US placeholder (`044B:00000409`,
  English letters). Alt+Shift switches languages and returns to the keyboard used last in
  the language, so a stray keyboard that had been chosen once (Win+Space, Ctrl+Shift, or
  left by 2.5's Substitutes, D22) came back now and then. D22 fixed only Substitutes.
- `langlist.ps1` (installer and Settings): for each Sulekhanee language it removes from the
  language list the bare layout (`LLLL:<klid>`) and, when the text service is there, the US
  placeholder (`LLLL:00000409`); a language left with only the bare layout leaves the list.
  Other keyboards (Windows' InScript...) stay (D25). TSF can keep such a layout enabled
  without the list showing it: layouts that TSF has enabled for the language
  (ITfInputProcessorProfileMgr::EnumProfiles, `tsfdefault.cs`) with the Sulekhanee layout's
  HKL (F<layout id>LLLL) or 0409LLLL are uninstalled with InstallLayoutOrTip(ILOT_UNINSTALL).
  The text service still types on the Sulekhanee layout: TSF loads it as the substitute.
  A Preload entry that loads the layout itself makes the list be written again.
- The installer repairs every keyboard it installs, also in a silent install without /LIST
  (`repair,...` lines). Sulekhanee Settings checks when it opens (`-Action check`, read
  only), says so in a message box, and repairs on OK / Apply.
- `tests/langlist_test.ps1` (run by build.cmd): the repair on made-up lists, and the TSF
  reader on the build computer (read only).
- Still a limit (D18): where an app has no TSF (old console windows, apps that switch it
  off) the layout alone types, so vowels are matras there.

## D35. Sulekhanee Editor: Alt+number languages, spoken switches, more old fonts (developer 2026-12-13)
The developer asked (in Kannada): Alt+1 to Alt+0 choose languages and Alt+- moves to the
next page of languages; users put the languages they want on those keys; a separate
"Select language" submenu lists the languages; the screen reader says the language when it
changes; Kruti Dev and other old ANSI fonts are converted ("essential for blind users"); a
run_from_source.cmd for testing; and the editor's bugs and untidy settings are fixed.
- Two sets of ten keys: Alt+1..Alt+9 and Alt+0. Usual keys: set 1 = Kannada, Sanskrit,
  Hindi, Marathi, Konkani, Telugu, Tamil, Malayalam, Punjabi on Alt+1..Alt+9; set 2 =
  Gujarati, Bengali, Assamese, Odia on Alt+1..Alt+4; English on Alt+0 in both. Alt+Minus
  (either minus key) moves to the next set and says what is on it; the language stays.
  A key with no language says so. Language, Choose the languages of the Alt+number keys
  (also in Settings): a list of the 20 keys and the language of the selected key (a
  language may sit on several keys, a key may have none). Saved as `AltKeys1` /
  `AltKeys2` in editor.ini (`KN,SA,...,EN`, `-` for none).
- No clash: these are accelerators of the editor window only. The menus' access keys are
  letters (the self-test checks that every menu's access keys are unique and that none on
  the menu bar is a digit or a minus), and AltGr (Ctrl+Alt) never matches them, so AltGr
  letters still type. Alt+number keys on the numeric keypad are left to Windows.
- Language, Select language: English and the 13 languages, the one in use checked, each
  with its Alt+number key (or "Set 2, Alt+1" when it is on the other set). The access keys
  of the old language items (1-9, then A-D) clashed with "Change my keys" (C); they now sit
  in this submenu, where they are unique.
- Speech goes to one place only, so nothing is said twice: NVDA through
  nvdaControllerClient(64).dll when that file is next to the editor and NVDA runs; JAWS
  through its FSAPI COM object when JAWS runs; otherwise the UI Automation notification
  (NVDA, Narrator, recent JAWS). Setting "Spoken messages go to" can keep it to Windows
  notifications. The editor does not ship the NVDA file (it is NVDA's).
- Old fonts: Tools, Old font text to Unicode (Nudi / Baraha Kannada, Kruti Dev and DevLys
  010 Hindi / Marathi / Sanskrit, Bamini Tamil, Bijoy / SutonnyMJ Bengali) and File, Open
  old-font file. Ctrl+Shift+U picks the font of the language in use (Kannada Nudi;
  Hindi, Marathi, Sanskrit, Konkani Kruti Dev; Tamil Bamini; Bengali, Assamese Bijoy;
  otherwise the font used last). Kruti Dev, Bamini and Bijoy are a C++ port of the npm
  package legacy-fonts-to-unicode 1.0.0 (MIT; tables from BharatType, aril and
  bijoy2unicode, all MIT), `src/editor/legacy_more*`, with the MIT notices kept.
- Fixes found in a review of the editor:
  - Settings are written when they change, and only the keys that changed. Before, every
    window wrote all its settings when it closed, so a window left open wrote back old
    values over what another window had saved, and its recent-file list replaced the
    other's. Word wrap, status bar, always on top, zoom and font were lost if the editor
    did not close normally. A window coming to the front reads the shared settings again
    (switch key, Alt+number keys, recent files...).
  - Find / Replace kept Match case and Match whole word only until the dialog was opened
    again.
  - Settings: grouped (Languages and keys, Files, Speech and window), "Encoding of new
    files" instead of "New files are saved as", and a button for the Alt+number keys.
  - "Change my keys" said that saving the key file changes every editor window at once;
    each window reads it when it comes to the front, and the message now says so.
- `run_from_source.cmd`: makes the tables, builds the editor and its tests, runs them, and
  starts `build\SulekhaneeEditor.exe` (with a file, if given). The GitHub build runs it too.

## D34. Sulekhanee Editor: an editor with its own keys and settings (developer 2026-12-13)
The developer asked (in Kannada) for a "Sulekhanee Editor": every language can be typed in
it; ASCII to Unicode and ANSI to Unicode converters; export to Word (.docx); the features of
Notepad and Baraha Pad; usable by blind and sighted users; its settings belong to it alone and
have nothing to do with the language DLLs installed for all of Windows; whichever language is
chosen, no key may clash with other programs; and its window must never be disabled or
hidden, however many other programs are open. C or C++, chosen for speed and accuracy.
- One C++17 program, `SulekhaneeEditor.exe` (`src/editor`), with a RichEdit 5 text box in
  plain text mode (what WordPad uses; NVDA, JAWS and Narrator read it like Notepad).
- It types with its own copy of the typing engine (`src/engine`, the same tables): keys
  pressed in its text box, and in its Find / Replace boxes, are turned into text in the
  message loop, before Windows' keyboard sees them. The text before the caret is read from
  the box itself, so matras are always right (D11). Letters arrive as WM_CHAR, as from a
  keyboard, so screen readers echo them. While an editor language is on, Windows' keyboards
  and input methods are switched off for these boxes only (ImmAssociateContextEx), so the
  installed Sulekhanee keyboards (or any other) cannot type over the editor's letters.
- English is typed with the editor's own US English keys by default (settable: the Windows
  keyboard that is on). So a Kannada layout that is on in Windows does not type in English
  mode either.
- No system-wide hot key, no keyboard hook, no change to Windows' language list: F12
  (settable: F11, F9, F8, Ctrl+Space, none) switches English and the last language,
  Ctrl+F12 / Ctrl+Shift+F12 go through all languages, all only inside the editor window.
  AltGr (right Alt) letters the layout does not have type nothing and do not open the menu.
- Own settings: `%APPDATA%\Sulekhanee\Editor\editor.ini`. Own key changes per language:
  `%APPDATA%\Sulekhanee\Editor\keys_<ID>.txt`, the same format as Edit layout (D21);
  Language, Change my keys opens the file in a new editor window, and saving it changes the
  keys at once. The keyboards' own files (`%APPDATA%\Sulekhanee\keys_<ID>.txt`) are not used.
- "ASCII" and "ANSI" Kannada: Nudi and Baraha (BRH) fonts store Kannada as Latin letters of
  one shared encoding. Tools, Nudi / Baraha text to Unicode converts the selection or the
  whole text (one Undo step); File, Open Nudi or Baraha file converts a whole file into a new
  document. Port of ASCII2Unicode by Aravinda VK (GPL-3.0-or-later, the same licence),
  `src/editor/legacy*`. (Kruti Dev, Bamini and Bijoy came in D35.)
- Export to Word writes a .docx itself (`src/editor/docx.cpp`, no Office needed): one
  paragraph per line, the editor's font and size, the language set for the Indic text.
- Notepad features: New, New window, Open, Save, Save as, encodings (UTF-8, UTF-8 BOM,
  UTF-16 LE/BE, ANSI with a warning before letters are lost), recent files, Print, Undo/Redo,
  Find / Replace / Go to, Time/Date, Word wrap, Font, Zoom, status bar (line, column,
  language, encoding, zoom), word count, digits to 0-9 or to the language's digits, drag and
  drop, command line file.
- The window: an ordinary top-level window with its own taskbar button, never owned by
  another program's window; message boxes and dialogs belong to it; nothing runs long enough
  to stop it from responding. View, Always on top keeps it above other windows (off by default).
- Speech: language changes, saves and replacements are said through a UI Automation
  notification and shown in the status bar; Ctrl+Shift+W says line, column and language.
- `build.cmd` runs `tests/editor_test.cpp` (converter, encodings, .docx) and the editor's
  `--selftest` (the real window and text box with key messages fed in).
- Undo: a conversion, Replace or Replace all goes in as one replacement (`EM_SETTEXTEX`
  with `ST_SELECTION | ST_KEEPUNDO`), so one Ctrl+Z takes it back. RichEdit's automatic
  font choice is switched off for that moment: when it chose a font for Kannada that
  replaced Latin text, Ctrl+Z emptied the document on the CI's Windows.

## D33. Curly quotes in Kannada; avagraha after आ (developer 2026-12-07)
The developer changed `kn.tsv` (` = ‘ “, ' = ’ ”, as in Sanskrit) and `sa.tsv` (avagraha
also after आ and ा). With that no key typed the plain ` ~ ' " any more, so they were put
on the Caps Lock layer of the same keys: Kannada Caps Lock+` = `, Caps Lock+Shift+` = ~,
Caps Lock+' = ', Caps Lock+Shift+' = "; Sanskrit Caps Lock+' = ', Caps Lock+Shift+' = ",
Caps Lock+Shift+` = ` (Caps Lock+` is virama + ZWNJ, D31; Sanskrit has no ~).

## D32. Devanagari: . once = ।, twice = ॥ (developer 2026-12-07)
"Press . once for danda, twice for double danda; then a key is free for >. This applies to
every Devanagari keyboard."
- New in the keyboard files: `[combinations]`, lines `key  before  after`. The key pressed
  right after `before` replaces it with `after` (engine: `ComboDef`, `Engine::ComboFor`; it
  is a context key for the layout-assist mode). Levels as in the key names: `.`,
  `Shift+.`, `Caps Lock+.`, `Caps Lock+Shift+.`.
- Sanskrit, Hindi, Marathi, Konkani: `.  ।  ॥`. Three presses give ॥। (the third starts a
  new danda). Sanskrit: Shift+. = > (was ॥), Caps Lock+. = full stop,
  Caps Lock+Shift+. = ॥ (was >). Hindi, Marathi, Konkani already had Shift+. = >.
- The developer then asked to do it ("do it"): Bengali, Assamese, Odia and Punjabi, whose .
  key also types ।, have the same combination.

## D31. Devanagari: nukta on Shift+X, ॐ on \ (developer 2026-12-07)
The developer changed `sa.tsv` and asked to check it and do the same on every Devanagari
keyboard: "Keep only ष and ़ on the x key. Put ॐ on the \ key; move what was there to a
similar place on the Caps Lock layer."
- Sanskrit: x = ष, Shift+X = ़ (a plain key, not the extension key). The developer's edit
  had made Shift+X a vowel "़ / ॢ" and put "ऌ " (with a trailing space) on Shift+Z; now
  Shift+Z is the vowel ऌ / ॢ (as Shift+X was, D10).
- Sanskrit: \ = ॐ, Shift+\ = ZWNJ (as before), Caps Lock+\ = ZWJ (was \ alone),
  Caps Lock+Shift+\ = |, Caps Lock+Shift+/ = \ (next to /).
- Sanskrit, from the developer's edit: ` = ‘, Shift+` = “ (the edit had left a ZWNJ after
  it, removed), ' = ’, Shift+' = ”. ॐ was on `; virama + ZWNJ (Shift+`) moved to
  Caps Lock+`.
- Hindi, Marathi, Konkani already had x = ष and Shift+X = nukta (D26). Now \ = ॐ,
  Shift+\ = | (as before), Caps Lock+\ = \; Caps Lock+Shift+O (ॐ before) types nothing.

## D30. Installer: a list of check boxes (developer 2026-12-07)
"Can the installer's interface be done differently?" The developer chose a list: the two
pages (keyboards to install, Alt+Shift list) each show one list view with check boxes
instead of 13 check boxes in two columns. One tab stop; Up / Down move, Space ticks,
screen readers say "checked"; a row says "installed" for an installed keyboard. Buttons
Tick all and Untick all. The Alt+Shift page lists only the keyboards being installed.
Code: `installer/checklist.nsh` (LV_* macros), rows generated in `generated/languages.nsh`.

## D29. One keyboard file per language, the same format for all (developer 2026-12-07)
"KLC only for Kannada and Sanskrit and something else for the rest - not like this.
Convert all KLC tables to tsv, with sections so they can be changed as needed; every
language its own tsv file, so making another language is easy."
- `input/layouts/<id>.tsv` holds exactly what every key types, for all 13 keyboards
  (Hindi, Marathi and Konkani; Bengali and Assamese no longer share a file). Sections
  follow the rows of the keyboard (the developer's choice): number row, top row, home
  row, bottom row, other keys, then extension and settings. Format:
  `input/layouts/README.md`; code: `tools/layoutfile.py`.
- The files were written from the 3.5.3 sources (KLC files + the rules of
  `klc2table.py`, the chart files + `CHART_COMMON`, then `capslayer.py`) and read back
  to the same keyboards. Differences in the generated tables only where nothing changes:
  the order of vowels, the plain/Shift text of vowel keys (the vowel table is used), and
  a Caps Lock row equal to the normal row (Tamil 8).
- Removed (developer: delete): `input/Kannada.klc`, `input/Sanskrit.klc`,
  `tools/klc2table.py` and its test, `tools/capslayer.py`, the shared chart files. The
  rules D1-D28 are now in the letters of the files themselves.
- `generated/missing_letters.txt` replaces the Caps Lock report: letters of each script
  that no key types.

## D28. No AltGr or Ctrl letters at all; more letters on Caps Lock (developer 2026-12-02)
"Move those (Kannada and Sanskrit AltGr letters). You can also refer to the Unicode charts
to add extra letters on the Caps Lock layer." Done in `tools/capslayer.py` for every keyboard
after its table is read:
- AltGr / Ctrl letters move to the Caps Lock row of the same key (AltGr/Ctrl -> Caps Lock,
  with Shift -> Caps Lock+Shift) where free, else to the next free Caps Lock place; a vowel
  with its matra on the two AltGr levels becomes one Caps Lock vowel (matra rule). Letters
  already on the keyboard (Sanskrit ऱ ऴ ड़ . >) only lose their AltGr place. Sanskrit's
  Ctrl+J ज्ञ and Ctrl+Shift+K क्ष are moved too (Ctrl+letter is a program shortcut).
- Letters of the script's Unicode block that no key types are added on free Caps Lock
  places, on the key of the first letter of their Unicode name (ॻ GGA -> g); a missing
  vowel with its missing sign becomes a Caps Lock vowel. Precomposed nukta letters are not
  added (consonant + nukta key). The avagraha is not added where `a` types it (D5).
- The developer's own Caps Lock rows (Sanskrit KLC) stay as they are.
- Every move: `generated/caps_layer_report.txt`; every key: `docs/KEYBOARDS.html`.
- A ligature (several characters, e.g. ಕ್ಷ) on the Caps Lock row is typed by the text
  service; the layout DLL alone cannot hold it there.

## D27. Caps Lock layer instead of AltGr; Hindi < > (developer 2026-12-02)
"Rarely used letters go to the Caps Lock layer; no AltGr - it can clash with other
applications." For the eleven chart keyboards:
- Hindi, Marathi, Konkani: Shift+, = <, Shift+. = > (the reference chart had ऎ ऒ there).
  ऎ ऒ are Caps Lock+e / Caps Lock+o, with the vowel rule (ॆ ॊ after a consonant).
- With Caps Lock on: `.` = full stop and Shift+. = ॥ (where `.` is the danda), `/` = /
  (Devanagari), Shift+2/6/7/8 = @ ^ & * (were AltGr+2/6/7/8 since D14).
- All other keys type the same with Caps Lock on. Engine: VowelDef shift 2 / 3 = vowel on
  the Caps Lock row (SGCap); a Caps Lock row that repeats the normal letter keeps the vowel
  rule.
- Kannada and Sanskrit keep their own AltGr letters (the developer's KLC layouts).
- The reference material's name is not used in the project: the chart files moved to
  `input/layouts/` (developer 2026-12-02).

## D26. Devanagari keys like Kannada; danda on the full-stop key (developer 2026-12-02)
- Hindi, Marathi, Konkani (`dev.tsv`): x = ष (was Shift+X), z = ञ, / = ङ (was Shift+Z;
  / moves to the Caps Lock layer, D27). Shift+X is the extension key, KaGaPa style as Kannada (D20): nukta
  after a consonant and the chart's combinations (ऋ -> ॠ, ृ -> ॄ, ऍ -> ॲ); alone nothing.
  Shift+Z is free.
- `.` = । in the scripts that use the danda: Devanagari, Bengali/Assamese, Odia, Punjabi.
  Full stop and ॥ on the Caps Lock layer (D27). Telugu, Tamil, Malayalam, Gujarati keep `.`.
- Chart format: optional Caps Lock / Caps Lock+Shift columns in `[keys]`; `[settings] extension
  Shift+X` (input/layouts/README.md). The other chart keyboards keep x as their
  extension key (D14).

## D25. Sulekhanee is the language's default keyboard (developer 2026-12-02)
"When the language also has InScript, Alt+Shift must select Sulekhanee." Being first in
the language list is not enough: TSF keeps a default keyboard per language
(ITfInputProcessorProfiles::SetDefaultLanguageProfile), which Alt+Shift uses. langlist.ps1
(installer) and Settings set it for every Sulekhanee keyboard they add, through
installer/tsfdefault.cs. Other keyboards of the language are kept (not removed).

## D24. "Installed" means the profile exists (2026-12-02)
TSF's UnregisterProfile / UnregisterCategory leave an empty key
`HKLM\SOFTWARE\Microsoft\CTF\TIP\{clsid}` (Category, LanguageProfile\0x....). The installer
and Settings took that as "installed", so after removing languages the installer asked every
time whether to remove them. Now "installed" = the profile key
`...\LanguageProfile\0x0000<lang>\{profile}` (plus the DLL files / layout key in the
installer); DllUnregisterServer deletes the whole TIP key; the installer deletes leftover
keys of languages that are not installed.

## D23. Windows 11 Notepad + NVDA: an NVDA setting, not a keyboard change (2026-12-01)
Developer's report: in Notepad NVDA speaks letters with typing echo off and repeats the word
after Space. Live test (NVDA 2026.3 log): with any text service active, NVDA treats input in
this Notepad as IME composition - letters as new text, the word again after Space - in every
output mode (plain, composition, WM_CHAR). Windows' own Kannada layout (no text service) is
echoed normally. With NVDA's Input Composition option "Report changes to the composition
string" off, the repeats stop (Notepad is then silent while typing). The alternative - our
layout DLL loaded under the text service (D16/D19) - gives normal echo but makes Windows list
the bare layout as a second keyboard (D22), so it is not used. Documented in the manual.

## D19. A matra is typed by the layout itself (2026-12-01)
Developer's report: in the Windows 11 Notepad NVDA behaves strangely while typing.
Live test (NVDA log): a character the text service writes - as a composition, as plain
TSF text or as WM_CHAR - is spoken once as text and again at the next key; posted
WM_CHAR and Unicode keystrokes are not echoed at all. Only real keystrokes typed by the
keyboard layout are echoed once, as with an MSKLC keyboard.
So the text service now lets a vowel key (or the extension key) through to the layout
whenever the layout types exactly what the rule asks for - the matra after a consonant,
the nukta after a consonant. It still writes the standalone vowel at the start of a
word, the avagraha and the replacements itself (there NVDA may still repeat the letter
in Notepad). Decided in OnTestKeyDown with a read-only look at the text before the
caret; recorded by the message hook.

## D20. Kannada nukta on Shift+X, as KaGaPa (developer 2026-12-01)
Shift+X is KaGaPa Nudi's special key ("ವಿಶೇಷ"): after a consonant it adds the nukta
(ಜ + Shift+X = ಜ಼), after ೃ it gives ೄ (ಕೃ -> ಕೄ), alone it writes nothing. Where the
text service is off, the layout types the nukta. ಌ and ೢ (were Shift+X, D10) moved to
AltGr+Z and Shift+AltGr+Z (AltGr+Z held the nukta, D17). Not taken from Nudi: ಸ +
Shift+X = ಽ (avagraha comes from `a`, D5).

## D21. Edit layout (first called "My keys"): users change keys without a rebuild (developer 2026-12-01; renamed 2026-12-02)
"Users must be able to put the letters they want on any key, without Claude."
Sulekhanee Settings has an **Edit layout** editor (standard controls): language, key (every
letter, digit and punctuation key, plain / Shift / AltGr / Shift+AltGr), what it normally
types, the new letters (literal or U+XXXX), and for a vowel the matra after a consonant.
It writes `%APPDATA%\Sulekhanee\keys_<ID>.txt` (UTF-8, one `key = letters` line per key,
format in `src/engine/customkeys.h`); the text service reads it when it starts and when a
window gets the focus (only if the file changed). My keys win over the layout's table;
a vowel follows the matra rule (D11). Ctrl and Alt shortcuts are never changed.
Limit: a changed key is written by the text service (not by the layout DLL), so in the
Windows 11 Notepad NVDA may repeat it (D19); where the text service is off (password
fields) the normal key is typed. Developers still change the shipped layout in the KLC /
chart files (docs/BUILD.md).

## D15. Licence and publisher (developer 2026-11-30)
GPL-3.0-or-later. Copyright and installer publisher: Computer Access group.

## D9. Sanskrit Shift+E / Shift+O (developer 2026-11-26)
Shift+E = ऎ alone, ॆ after a consonant; Shift+O = ऒ alone, ॊ after a consonant
(ऐ ै and औ ौ are on Shift+Y and Shift+V). AltGr+`,` (old ऎ) is now empty.

## D7. Space key
Space is not handled by the keyboard: the application receives the real Space key,
so screen readers announce it and "speak typed words" works.

## Note on Sanskrit
- Sanskrit has no short e or o. The Devanagari e and o (ए, ओ) are long, so Sanskrit typing uses only the long forms.
