# Sulekhanee Native Keyboard

Sulekhanee is a free set of keyboards for typing Indian languages on Windows 10 and 11. One
key types both forms of a vowel, so there is less to learn and typing stays simple. It is made
for everyone who writes Indian languages, works with screen readers such as NVDA, and is
especially comfortable for typing Sanskrit.

It has keyboards for thirteen languages: Sanskrit (संस्कृतम्), Kannada (ಕನ್ನಡ), Hindi (हिन्दी),
Marathi (मराठी), Konkani (कोंकणी), Telugu (తెలుగు), Tamil (தமிழ்), Malayalam (മലയാളം),
Punjabi (ਪੰਜਾਬੀ), Gujarati (ગુજરાતી), Bengali (বাংলা), Assamese (অসমীয়া) and Odia (ଓଡ଼ିଆ).

## Getting started

1. Download `SulekhaneeNativeKeyboard-Setup-<version>.exe` from the
   [latest release](../../releases/latest) and run it.
2. Tick the languages you want, then the keyboards that Alt+Shift should switch to.
3. In any program, press Alt+Shift or Win+Space to choose a Sulekhanee keyboard, and type.
   If the keyboard does not appear, sign out of Windows and sign in again.

Most consonants are on the English letter that sounds like them, and Shift usually gives the
aspirated letter: in Kannada, `k` is ಕ and `Shift+K` is ಖ. The `f` key joins consonants, so
`k n f n w` types ಕನ್ನಡ. A vowel key writes the vowel sign (matra) after a consonant and the
standalone vowel anywhere else: `k e` types ಕೆ, and `e` alone types ಎ.

The [user manual](docs/USER_MANUAL.html) explains everything step by step, with a short
section in Kannada, and [the key list](docs/KEYBOARDS.html) shows every key of every keyboard.
To remove Sulekhanee, uninstall it in Windows Settings, under Installed apps.

## What it can do

- **Works where you work.** You can type in Word, Chrome, Edge, Notepad and other programs,
  with no pop-up word lists. A few old programs do not support the vowel rule fully; the
  manual says what to do there.
- **Made for Sanskrit.** The avagraha comes by itself: press `a` after ए or ओ, and `s o a`
  types सोऽ, as in सोऽहम्. The Kannada keyboard does the same, so Sanskrit can also be typed
  in Kannada script.
- **Speaks what you type.** Screen readers announce the letters as you type them, and the
  installer and settings can be used entirely from the keyboard.
- **Yours to change.** In Sulekhanee Settings you can change any key, the switching shortcut,
  and the keyboards in your Alt+Shift list.
- **Has its own editor.** Sulekhanee Editor is a simple text editor in the Start menu. `F12`
  switches between English and your language, and `Alt+1` to `Alt+0` choose a language
  directly. It converts text typed in old fonts to Unicode with `Ctrl+Shift+U` (Nudi, Baraha,
  Kruti Dev, Bamini and Bijoy) and exports to Word with `Ctrl+Shift+E`.

If something does not work as you expect, or you have an idea, please
[tell us on the issues page](../../issues).

## Why Sulekhanee was made

The computer keyboard was designed for the English alphabet. It does not have enough keys for
both the vowel signs that join a consonant and the vowels that stand alone, which made typing
Kannada, Hindi, Sanskrit and other Indian languages very hard. The InScript layout was
available, but people who had learned to type in English found it difficult to learn, and only
a few typists learned it, because they had to.

We therefore made a new layout named Sulekhanee with Microsoft Keyboard Layout Creator
(MSKLC), Microsoft's own program for making keyboards. That
[earlier project](https://github.com/Computer-access/SulekhaneeNativeKeyboareLayout) is still
on GitHub. It worked smoothly in every program, but it needed separate keys for the vowel
signs and the standalone vowels, so it still took effort to learn.

Typing programs such as Baraha, BhashaIME, Nudi and Keyman were also available. In my
experience, word processors such as Microsoft Office sometimes stopped responding while they
were running. They also got in the way of screen reader users, who depend on keyboard
shortcuts to open, close and move between programs.

We needed a keyboard that works everywhere as smoothly as an MSKLC layout and types both forms
of a vowel with one key. Sulekhanee Native Keyboard was written in C++ to do that.

Its design brings together ideas from several sources. The way of typing follows the method of
[K. P. Rao](https://en.wikipedia.org/wiki/K._P._Rao), who adapted the English keyboard to
Kannada. Other ideas came from Baraha and similar programs; the editor, for example, was
planned with the features of Notepad and Baraha Pad in mind. In Kannada, a few keys, such as
`Shift+X` for the nukta, follow the KaGaPa Nudi layout. The Kannada and Sanskrit layouts are
our own, and the other eleven languages follow reference keyboard charts.

Dr. Narayan Raikar

## For developers

Each language has two parts: a Windows keyboard layout, which types the ordinary keys, and a
C++ text service (TSF), which applies the vowel rule. Both are generated from one plain text
file per language, so a layout can be changed without touching the code.

- `input/layouts/` holds the keys of each keyboard, one file per language.
- `tools/` holds the language list and version (`languages.py`) and the Python scripts that
  check the layouts and generate the tables.
- `src/engine/` is the typing rule, in plain C++17 without Windows code.
- `src/tsf/` is the text service, and `src/kbd/` the keyboard layout DLLs.
- `src/settings/` is Sulekhanee Settings, and `src/editor/` is Sulekhanee Editor.
- `installer/` is the NSIS installer, `tests/` the tests, and `docs/` the documents.

To build everything you need MSYS2 with 64-bit and 32-bit MinGW GCC, Python 3 and NSIS 3; then
run `build_all.cmd`. To build and start only the editor, run `run_from_source.cmd`. The
[build instructions](docs/BUILD.md) give the details, including how to change a layout or add
a language. The reasons behind the layouts are in the
[layout decisions](docs/DECISIONS.md), the keys that need a native reader's check are in the
[chart review](docs/CHART_REVIEW.md), and the history of versions is in the
[changelog](CHANGELOG.md).

Sulekhanee is free software under the [GNU General Public License v3.0 or later](LICENSE).
Copyright © Computer Access group. The Nudi and Baraha conversion is based on
[ASCII2Unicode](https://github.com/aravindavk/ascii2unicode) by Aravinda VK
(GPL-3.0-or-later). The Kruti Dev, Bamini and Bijoy conversion is ported from
legacy-fonts-to-unicode, which builds on BharatType, aril and bijoy2unicode; their licence
notices are in `src/editor/legacy_more.cpp`. The reference charts themselves are not part of
this project.

## Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by
[SignPath Foundation](https://signpath.org).

- Committers and reviewers: [members of Computer-access](https://github.com/orgs/Computer-access/people)
- Approvers: [owners of Computer-access](https://github.com/orgs/Computer-access/people?query=role%3Aowner)

Only files built by GitHub Actions from the source code in this repository are signed.
Every signing request is approved by hand by an approver. Details: [docs/SIGNING.md](docs/SIGNING.md).

Privacy: this program will not transfer any information to other networked systems unless
specifically requested by the user or the person installing or operating it. The keyboards
work entirely on your computer; nothing you type is stored or sent. See
[PRIVACY.md](PRIVACY.md).
