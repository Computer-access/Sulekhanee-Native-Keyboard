# Sulekhanee Native Keyboard

Simple, fast keyboards for Windows 10 and 11 for everyone who writes Indian languages,
made especially for typing **Sanskrit** comfortably. Thirteen languages:

संस्कृतम् Sanskrit · ಕನ್ನಡ Kannada · हिन्दी Hindi · मराठी Marathi · कोंकणी Konkani ·
తెలుగు Telugu · தமிழ் Tamil · മലയാളം Malayalam · ਪੰਜਾਬੀ Punjabi · ગુજરાતી Gujarati ·
বাংলা Bengali · অসমীয়া Assamese · ଓଡ଼ିଆ Odia

## The idea
One key gives a vowel. After a consonant it writes the vowel sign (matra), anywhere else
the standalone vowel: <kbd>k</kbd> <kbd>e</kbd> = ಕೆ, <kbd>e</kbd> = ಎ. No dead keys, no
composition windows, no pop-up word lists: you simply type and the right letter appears.

## Made for Sanskrit
- Sanskrit has its own layout, designed by the authors for Sanskrit texts, with all its
  letters on the keyboard (ऋ ॠ and the other vowels, anusvara, visarga).
- **Avagraha (ऽ) comes by itself**: press <kbd>a</kbd> right after ए / ओ or their signs
  (े ो) and you get ऽ, as Sanskrit needs: <kbd>s</kbd> <kbd>o</kbd> <kbd>a</kbd> = सोऽ
  (सोऽहम्). No special key to remember.
- **Sanskrit in Kannada script** works the same way: <kbd>a</kbd> after ಏ ಓ (and ಎ ಒ) gives
  ಽ, so Sanskrit texts can be typed in Kannada letters too.

## For every language
- Kannada and Sanskrit use the authors' own layouts; the other languages follow the
  reference keyboard charts ([docs/KEYBOARDS.html](docs/KEYBOARDS.html) lists every key).
- Works in every app (Word, Chrome/Edge, Notepad, ...), in 64- and 32-bit programs.
- Change any key yourself in **Sulekhanee Settings**, Edit layout.
- Switch with <kbd>Alt+Shift</kbd> or <kbd>Win+Space</kbd>; **Sulekhanee Settings** also sets
  the switching keys, the keyboards in the list, per-app keyboards and more.
- Screen readers such as NVDA announce the typed letters too.
- **Sulekhanee Editor**: a Notepad-style editor with its own keys and settings for every
  language (F12 switches inside the editor only, Alt+1 to Alt+0 choose a language), old
  fonts to Unicode (Nudi / Baraha, Kruti Dev, Bamini, Bijoy) and export to Word (.docx).
  To try it from the source: `run_from_source.cmd`.

## Install
Download `SulekhaneeNativeKeyboard-Setup-<version>.exe` from the
[releases](../../releases), run it, tick your languages. See the
[user manual](docs/USER_MANUAL.html).

## Build
See [docs/BUILD.md](docs/BUILD.md). In short: MSYS2 with 64- and 32-bit MinGW GCC,
Python 3 and NSIS 3, then `build_all.cmd`.

## Documents
- [User manual](docs/USER_MANUAL.html)
- [Keys of every keyboard](docs/KEYBOARDS.html)
- [Build instructions](docs/BUILD.md)
- [Layout decisions](docs/DECISIONS.md) and [chart review](docs/CHART_REVIEW.md)
- [Code signing](docs/SIGNING.md)
- [Changelog](CHANGELOG.md)

## Code signing policy
Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by
[SignPath Foundation](https://signpath.org).

- Committers and reviewers: [members of Computer-access](https://github.com/orgs/Computer-access/people)
- Approvers: [owners of Computer-access](https://github.com/orgs/Computer-access/people?query=role%3Aowner)

Only files built by GitHub Actions from the source code in this repository are signed.
Every signing request is approved by hand by an approver. Details: [docs/SIGNING.md](docs/SIGNING.md).

## Privacy policy
This program will not transfer any information to other networked systems unless
specifically requested by the user or the person installing or operating it.
The keyboards work entirely on your computer; nothing you type is stored or sent.
See [PRIVACY.md](PRIVACY.md).

## Licence
Copyright © Computer Access group. Free software under the
[GNU General Public License v3.0 or later](LICENSE).
The key positions of the eleven chart keyboards were taken from keyboard charts the
developer gave as a reference; the reference material is not part of this project.
