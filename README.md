# Sulekhanee Native Keyboard

Keyboards for Windows 10 and 11 for thirteen Indian languages, made with screen-reader
users in mind:

ಕನ್ನಡ Kannada · संस्कृतम् Sanskrit · हिन्दी Hindi · मराठी Marathi · कोंकणी Konkani ·
తెలుగు Telugu · தமிழ் Tamil · മലയാളം Malayalam · ਪੰਜਾਬੀ Punjabi · ગુજરાતી Gujarati ·
বাংলা Bengali · অসমীয়া Assamese · ଓଡ଼ିଆ Odia

## The idea
One key gives a vowel. After a consonant it writes the vowel sign (matra), anywhere else
the standalone vowel: <kbd>k</kbd> <kbd>e</kbd> = ಕೆ, <kbd>e</kbd> = ಎ. No dead keys, no
composition windows, nothing to look at - you type and hear the letters.

- Kannada and Sanskrit use the authors' own layouts; the other languages follow the
  reference keyboard charts ([docs/KEYBOARDS.html](docs/KEYBOARDS.html) lists every key).
- Works in every app (Win32, Word, Chrome/Edge, WPF, ...), in 64- and 32-bit programs.
- Typed letters and Space are announced by screen readers (tested with NVDA).
- Switch with <kbd>Alt+Shift</kbd> or <kbd>Win+Space</kbd>; **Sulekhanee Settings** sets
  the switching keys, the keyboards in the list, per-app keyboards and more.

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

## Licence
Copyright © Computer Access group. Free software under the
[GNU General Public License v3.0 or later](LICENSE).
The key positions of the eleven chart keyboards were taken from keyboard charts the
developer gave as a reference; the reference material is not part of this project.
