# Keyboard charts

One file per script, transcribed by hand (2026-11-30) from the keyboard charts the
developer gave as a reference, then changed by the developer's decisions
(docs/DECISIONS.md). The reference material is not part of this repository.
`docs/CHART_REVIEW.md` lists the places that need a native reader's check.

## File format (UTF-8, tab separated, `#` starts a comment)

    [keys]       key  plain  shift  [caps  [caps+shift]]
                                            one row per key; '-' = nothing;
                                            the last two columns are optional: the
                                            letters with Caps Lock on (D27)
    [vowels]     key  shift  standalone  matra
                 shift 0 / 1 = plain / Shift; 2 / 3 = with Caps Lock (D27)
                 (matra '' = inherent a: nothing after a consonant)
    [extension]  before  after              the extension key turns `before` into `after`
    [settings]   nukta <char>               the extension key after a consonant adds this
                 candrabindu <char>         Shift+8
                 extension Shift+X          the extension key is Shift+X (KaGaPa style)
                                            instead of x (D26, dev.tsv)

AltGr is not used in these files: AltGr combinations clash with shortcuts of other
programs (D27). Rarely used letters go on the Caps Lock layer.

Changes by the developer: dev.tsv x = ष, z = ञ, / = ङ, Shift+X = extension key (D26);
`.` = । in dev.tsv, ben.tsv, ori.tsv, gur.tsv (D26); Caps Lock layer: full stop and ॥ on
the `.` key, / on the `/` key, ऎ ऒ on e and o (dev.tsv), @ ^ & * on Shift+2/6/7/8 (D27).

Which file is which keyboard: dev = Hindi, Marathi, Konkani; ben = Bengali, Assamese;
gur = Punjabi; guj = Gujarati; ori = Odia; tel = Telugu; tam = Tamil; mal = Malayalam.

`key` uses the KLC virtual-key names: A..Z, 0..9, OEM_COMMA, OEM_PERIOD, ...
Rows not listed (digits, punctuation, Space) are the same for every script and are
added by `tools/gen_tables.py` (see `CHART_COMMON` there).