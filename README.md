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

## Background: why Sulekhanee was made

### The difficulty
As you all know, the computer keyboard was designed around the English alphabet. This made it
very hard to type Indian languages such as Kannada, Hindi and Sanskrit: there were not enough
keys for both the vowel signs (matras) that join a consonant and the vowels that stand alone.
Indian languages could be typed with the InScript layout, but people who had learned to type
in English found it rather difficult to learn. Only a few typists learned it, because they
had to.

### The first Sulekhanee layout
So a new keyboard layout named Sulekhanee was made with Microsoft Keyboard Layout Creator
(MSKLC), Microsoft's own program for making Windows keyboard layouts. That earlier project is
still on GitHub:
[Kannada Phonetic Keyboard Sulekhanee](https://github.com/Computer-access/SulekhaneeNativeKeyboareLayout).
It still needed separate keys for the vowel signs and the standalone vowels, so learning to
type with it remained somewhat difficult.

### Other typing programs
There were also programs for typing Indian languages, such as Baraha, BhashaIME, Nudi and
Keyman. In my experience, word processors such as Microsoft Office sometimes stopped
responding while these programs were running. For screen reader users they also got in the way
of working with keyboard shortcuts: moving from one app to another, and opening and closing
apps.

### The present Sulekhanee
What we needed was a keyboard that works smoothly in every app without getting in the way,
just as an MSKLC keyboard does, and that types both forms of a vowel with one key: the vowel
sign where it is needed, and the standalone vowel elsewhere. Sulekhanee Native Keyboard,
written in C++, was made for exactly this. It draws on various sources, and its layout follows
the method of K. P. Rao's keyboard layout.

It comes with Sulekhanee Editor, where you can switch between all the languages and type in
the ones you need. The editor also converts text typed in old ANSI fonts to Unicode, exports
your writing to a Word document, and has many other features.

Please [download and install](#install) Sulekhanee, type with it, and
[tell us freely](../../issues) about your experience and any difficulty you meet.

Dr. Narayan Raikar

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
