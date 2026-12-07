# Keyboard files

One file per language, named by its id in `tools/languages.py`: `kn.tsv` Kannada,
`sa.tsv` Sanskrit, `hi.tsv` Hindi, `mr.tsv` Marathi, `kok.tsv` Konkani, `te.tsv` Telugu,
`ta.tsv` Tamil, `ml.tsv` Malayalam, `pa.tsv` Punjabi, `gu.tsv` Gujarati, `bn.tsv` Bengali,
`as.tsv` Assamese, `or.tsv` Odia.

A file holds exactly what every key of its keyboard types; the build reads nothing else
(D29). Kannada and Sanskrit came from the developer's own KLC layouts with the rules of
D1-D20, the others from the keyboard charts the developer gave as a reference; both with
the Caps Lock layer of D27/D28. `docs/CHART_REVIEW.md` lists places of the chart keyboards
that need a native reader's check.

## Format

UTF-8 text, columns separated by tabs. A line starting with `#` is a comment.

### Keys: one section per row of the keyboard

    [number row]    ` 1 2 3 4 5 6 7 8 9 0 - =
    [top row]       q w e r t y u i o p [ ] \
    [home row]      a s d f g h j k l ; '
    [bottom row]    z x c v b n m , . /
    [other keys]    Space, Num. (the full stop of the number pad)

Each line: `Key  Unshifted  Shift  Caps Lock  Caps Lock + Shift`

    k	ಕ	ಖ	ಕ್ಷ
    e	ಎ / ೆ	ಏ / ೇ
    a	ಅ / nothing	ಆ / ಾ	ೖ	ೳ
    3	೩	̄	#	nothing

- A cell is the letters the key types: one letter, or several (`ಕ್ಷ`).
- `ಎ / ೆ` is a vowel: the letter is typed alone, the matra after a consonant.
  `ಅ / nothing` types nothing after a consonant (the inherent a).
- `nothing`: the key types nothing at that level.
- `U+200C`: a character by its code, for characters you cannot see (space, ZWNJ,
  ZWJ). Several parts are separated by spaces: `್ U+200C` is virama + ZWNJ.
- The two Caps Lock columns may be left out, or say `same`: Caps Lock then does not
  change the key. A key that has one Caps Lock letter types `same` or `nothing` in the
  other column.
- Keys are not typed with AltGr or Ctrl (D27, D28): rare letters go on Caps Lock.
- Every key of the five sections is listed in every file (the build checks this).

### [extension]

The extension key (`[settings]`) right after `before` replaces it with `after`:

    # before	after
    ೃ	ೄ

### [combinations]

A key pressed right after `Before` replaces those characters with `After`. The key name
may start with `Shift+`, `Caps Lock+` or `Caps Lock+Shift+`:

    # Key	Before	After
    .	।	॥

(Devanagari: . once types ।, twice ॥, D32.)

### [settings]

    extension key	Shift+x       x, Shift+x or none
    nukta	಼                    the extension key after any other consonant adds this
    avagraha	ಽ                 the a key right after one of the next letters types this
    avagraha after	ಎ ಏ ಒ ಓ ೆ ೇ ೊ ೋ

## Making a keyboard from another one

Copy the file of a keyboard with a similar layout to `<new id>.tsv` and change the letters
section by section: the rows keep their keys, only the letters change. Add the language to
`tools/languages.py`. After `build.cmd`, `generated/missing_letters.txt` lists the letters
of the new script that no key types yet.

## Checks

`build.cmd` reads every file (`tools/test_layouts.py`); a mistake stops the build with the
file name and line number. `python tools\layoutfile.py check` reads them on their own and
says whether each one is in the standard form (the form the converter writes).
