"""Keyboard files: input/layouts/<id>.tsv, one per language (D29).

    python tools/layoutfile.py check        read every keyboard file and say whether it is
                                             readable and in the standard form
    python tools/layoutfile.py format       write every file in the standard form (the
                                             keys stay; comments of your own are lost)

The file holds exactly what each key types; the build reads nothing else. Format
(UTF-8, tab separated, `#` starts a comment line), see input/layouts/README.md:

  [number row] [top row] [home row] [bottom row] [other keys]
      key  alone  Shift  [Caps Lock  [Caps Lock+Shift]]
  [extension]
      before  after          the extension key turns `before` into `after`
  [settings]
      extension key  x | Shift+x | none
      nukta          the extension key after any other consonant adds this
      avagraha       the `a` key right after one of `avagraha after` types this
      avagraha after

A cell is letters, or U+XXXX codes (separated by spaces), or `nothing`. A vowel is
"letter / matra": the letter alone, the matra after a consonant ("ಅ / nothing" types
nothing after a consonant). Caps Lock cells left out or `same` type what the key types
without Caps Lock.
"""
from __future__ import annotations

import os
import sys
import unicodedata

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LAYOUTS = os.path.join(ROOT, "input", "layouts")

SGCAP = 2  # KeyDef.cap bit: the key has its own Caps Lock row (src/engine/layout.h)

# (section, [(key name in the file, scan code, virtual key)]) in keyboard order.
# The key names are those of Settings > Edit layout (src/engine/customkeys.cpp).
_ROWS = [
    ("number row", "` 0x29 0xC0|1 0x02 0x31|2 0x03 0x32|3 0x04 0x33|4 0x05 0x34|5 0x06 0x35|"
                   "6 0x07 0x36|7 0x08 0x37|8 0x09 0x38|9 0x0A 0x39|0 0x0B 0x30|- 0x0C 0xBD|= 0x0D 0xBB"),
    ("top row", "q 0x10 0x51|w 0x11 0x57|e 0x12 0x45|r 0x13 0x52|t 0x14 0x54|y 0x15 0x59|u 0x16 0x55|"
                "i 0x17 0x49|o 0x18 0x4F|p 0x19 0x50|[ 0x1A 0xDB|] 0x1B 0xDD|\\ 0x2B 0xDC"),
    ("home row", "a 0x1E 0x41|s 0x1F 0x53|d 0x20 0x44|f 0x21 0x46|g 0x22 0x47|h 0x23 0x48|"
                 "j 0x24 0x4A|k 0x25 0x4B|l 0x26 0x4C|; 0x27 0xBA|' 0x28 0xDE"),
    ("bottom row", "z 0x2C 0x5A|x 0x2D 0x58|c 0x2E 0x43|v 0x2F 0x56|b 0x30 0x42|n 0x31 0x4E|"
                   "m 0x32 0x4D|, 0x33 0xBC|. 0x34 0xBE|/ 0x35 0xBF"),
    ("other keys", "Space 0x39 0x20|Num. 0x53 0x6E"),
]
SECTIONS = [(name, [(n, int(sc, 16), int(vk, 16)) for n, sc, vk in (k.split(" ") for k in keys.split("|"))])
            for name, keys in _ROWS]
KEYS = {n: (sc, vk) for _, row in SECTIONS for n, sc, vk in row}
KEY_OF_SC = {sc: n for n, (sc, _) in KEYS.items()}
LEVELS = ["alone", "Shift", "Caps Lock", "Caps Lock+Shift"]
KEY_HEADER = "# Key\tUnshifted\tShift\tCaps Lock\tCaps Lock + Shift"


class LayoutError(ValueError):
    pass


# ---- cells -----------------------------------------------------------------
def _invisible(c: str) -> bool:
    return c in " \t​‌‍ " or ord(c) < 0x20 or unicodedata.category(c) in ("Cf", "Zs")


def format_text(s) -> str:
    """Letters as they are; invisible characters as U+XXXX; None and "" as `nothing`."""
    if not s:
        return "nothing"
    parts, run = [], ""
    for c in s:
        if _invisible(c):
            if run:
                parts.append(run)
                run = ""
            parts.append(f"U+{ord(c):04X}")
        else:
            run += c
    if run:
        parts.append(run)
    return " ".join(parts)


def parse_text(cell: str):
    """Inverse of format_text: None for `nothing`."""
    v = cell.strip()
    if v.lower() == "nothing":
        return None
    out = ""
    for tok in v.split(" "):
        if not tok:
            continue
        if len(tok) > 2 and tok[:2].upper() == "U+":
            try:
                out += chr(int(tok[2:], 16))
            except ValueError:
                raise LayoutError(f"bad code {tok!r}") from None
        else:
            out += tok
    if not out:
        raise LayoutError("empty cell (write nothing)")
    return out  # as written: no normalisation (NFC would split precomposed nukta letters like ग़)


def format_cell(value, vowel) -> str:
    if vowel:
        alone, matra = vowel
        return f"{format_text(alone)} / {format_text(matra)}"
    return format_text(value)


def parse_cell(cell: str):
    """Returns ("text", value) or ("vowel", (alone, matra))."""
    if " / " in cell:
        a, m = cell.split(" / ", 1)
        alone = parse_text(a)
        if alone is None:
            raise LayoutError(f"a vowel needs its letter: {cell!r}")
        return "vowel", (alone, parse_text(m) or "")
    return "text", parse_text(cell)


# ---- reading ---------------------------------------------------------------
def read(path: str) -> dict:
    """Reads a keyboard file into the tables of tools/gen_tables.py."""
    keys, vowels, ext, settings, combos = {}, [], [], {}, []
    section = None
    known = {name for name, _ in SECTIONS} | {"extension", "settings", "combinations"}
    with open(path, encoding="utf-8-sig") as f:
        for no, raw in enumerate(f, start=1):
            line = raw.rstrip("\r\n")
            where = f"{os.path.basename(path)} line {no}"
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            try:
                if "\t" not in line and line.strip().startswith("[") and line.strip().endswith("]"):
                    section = line.strip().strip("[]").strip().lower()
                    if section not in known:
                        raise LayoutError(f"unknown section [{section}]")
                    continue
                cells = line.split("\t")
                if section is None:
                    raise LayoutError("a line before the first [section]")
                if section == "extension":
                    if len(cells) != 2:
                        raise LayoutError("an extension line needs: before, after")
                    a, b = parse_text(cells[0]), parse_text(cells[1])
                    if a is None or b is None:
                        raise LayoutError("an extension line needs two letters")
                    ext.append((a, b))
                elif section == "combinations":
                    if len(cells) != 3:
                        raise LayoutError("a combination line needs: key, before, after")
                    sc, level = parse_key_level(cells[0])
                    a, b = parse_text(cells[1]), parse_text(cells[2])
                    if a is None or b is None:
                        raise LayoutError("a combination needs a character before and after")
                    combos.append((sc, level, a, b))
                elif section == "settings":
                    settings[cells[0].strip().lower()] = cells[1] if len(cells) > 1 else ""
                else:
                    name = cells[0].strip()
                    if name not in KEYS:
                        raise LayoutError(f"unknown key {name!r}")
                    if name in keys:
                        raise LayoutError(f"key {name!r} is listed twice")
                    if len(cells) < 3 or len(cells) > 5:
                        raise LayoutError(f"key {name!r} needs 2 to 4 columns after its name")
                    keys[name] = [parse_cell(c) if c.strip() and c.strip().lower() != "same" else None
                                  for c in cells[1:]]
                    if keys[name][0] is None or keys[name][1] is None:
                        raise LayoutError(f"key {name!r}: alone and Shift cannot be empty (write nothing)")
            except LayoutError as e:
                raise LayoutError(f"{where}: {e}") from None

    out_keys = []
    for name, cells in keys.items():
        sc, vk = KEYS[name]
        st = [None] * 8
        layout = [None, None]  # what the key types at plain / Shift (a vowel key: its matra)
        for i in (0, 1):
            kind, v = cells[i]
            if kind == "vowel":
                vowels.append((sc, i, v[0], v[1]))
                st[i] = v[0]
                layout[i] = v[1] or v[0]
            else:
                st[i] = v
                layout[i] = v
        caps = None
        if any(c is not None for c in cells[2:]):
            caps = []
            for i in (0, 1):
                c = cells[2 + i] if 2 + i < len(cells) else None
                if c is None:
                    caps.append(layout[i])  # same as without Caps Lock
                elif c[0] == "vowel":
                    vowels.append((sc, 2 + i, c[1][0], c[1][1]))
                    caps.append(c[1][1] or c[1][0])  # the layout types the matra
                else:
                    caps.append(c[1])
        out_keys.append({"sc": sc, "vk": vk, "cap": SGCAP if caps else 0, "by_state": st, "caps": caps})
    out_keys.sort(key=lambda k: k["sc"])
    vowels.sort(key=lambda v: (v[2], v[1]))

    def setting(name, default=None):
        v = settings.get(name)
        return default if v is None else parse_text(v)

    xk = settings.get("extension key", "none").strip().lower()
    if xk not in ("x", "shift+x", "none"):
        raise LayoutError(f"{os.path.basename(path)}: extension key must be x, Shift+x or none")
    ava = setting("avagraha")
    return {
        "keys": out_keys, "vowels": vowels, "ext": ext,
        "ext_sc": 0 if xk == "none" else KEYS["x"][0], "ext_shift": 1 if xk == "shift+x" else 0,
        "nukta": setting("nukta"),
        "avagraha": (ava, setting("avagraha after") or "") if ava else None,
        "combos": combos,
        "ligatures": [],
    }


LEVEL_PREFIX = ["", "Shift+", "Caps Lock+", "Caps Lock+Shift+"]


def parse_key_level(text: str):
    """"Shift+." -> (scan code of ., 1). Levels: 0 plain, 1 Shift, 2 Caps Lock, 3 both."""
    t = text.strip()
    level = 0
    for prefix, bit in (("caps lock+", 2), ("shift+", 1)):
        while t.lower().startswith(prefix) and len(t) > len(prefix):
            level |= bit
            t = t[len(prefix):]
    if t not in KEYS:
        raise LayoutError(f"unknown key {text.strip()!r}")
    return KEYS[t][0], level


def format_key_level(sc: int, level: int) -> str:
    return LEVEL_PREFIX[level] + KEY_OF_SC[sc]


# ---- writing ---------------------------------------------------------------
def write(data: dict, title: str) -> str:
    """The standard form of a keyboard file (also used to convert the old sources)."""
    vowel_at = {(sc, sh): (a, m) for sc, sh, a, m in data["vowels"]}
    by_sc = {k["sc"]: k for k in data["keys"]}
    for sc in by_sc:
        if sc not in KEY_OF_SC:
            raise LayoutError(f"scan code 0x{sc:02X} has no key name")
    out = [
        f"# Sulekhanee Native Keyboard - {title}",
        "# Key layout file: defines every character this keyboard types.",
        "#",
        "# Format: one key per line, columns separated by a Tab character:",
        "#   Key | Unshifted | Shift | Caps Lock | Caps Lock + Shift",
        "#",
        "# Cell values:",
        "#   text             the character or characters the key types",
        "#   vowel / sign     a vowel: the independent vowel is typed at the start of a",
        "#                    syllable, the vowel sign (matra) after a consonant",
        "#   vowel / nothing  a vowel with no sign (the inherent a)",
        "#   nothing          the key types no character at this level",
        "#   U+XXXX           a character by its Unicode code point; used for invisible",
        "#                    characters such as space (U+0020), ZWNJ (U+200C), ZWJ (U+200D)",
        "#   same             Caps Lock columns only: as without Caps Lock",
        "# The two Caps Lock columns may be omitted when Caps Lock does not change the key.",
        "#",
        "# Lines starting with # are comments. Full description: input/layouts/README.md",
    ]
    for section, row in SECTIONS:
        lines = []
        for name, sc, vk in row:
            k = by_sc.get(sc)
            if not k:
                continue
            if k["vk"] != vk:
                raise LayoutError(f"key {name}: virtual key 0x{k['vk']:02X}, expected 0x{vk:02X}")
            st = k["by_state"]
            if any(st[i] for i in range(2, 8)):
                raise LayoutError(f"key {name}: AltGr / Ctrl letters cannot be written (D28)")
            layout = []
            cells = []
            for i in (0, 1):
                v = vowel_at.get((sc, i))
                cells.append(format_cell(st[i], v))
                layout.append((v[1] or v[0]) if v else st[i])
            if k["cap"] & SGCAP:
                caps = ((k["caps"] or []) + [None, None])[:2]
                cc = []
                for i in (0, 1):
                    v = vowel_at.get((sc, 2 + i))
                    if v:
                        cc.append(format_cell(None, v))
                    elif caps[i] == layout[i]:
                        cc.append("same")
                    else:
                        cc.append(format_text(caps[i]))
                while cc and cc[-1] == "same":
                    cc.pop()
                cells += cc
            lines.append(name + "\t" + "\t".join(cells))
        if lines:
            out += ["", f"[{section}]", KEY_HEADER] + lines
    out += ["", "[extension]",
            "# The extension key, typed right after the first character, replaces it with the second.",
            "# Before\tAfter"]
    out += [f"{format_text(a)}\t{format_text(b)}" for a, b in data["ext"]]
    out += ["", "[combinations]",
            "# The key, pressed right after the Before characters, replaces them with After.",
            "# Key names: . Shift+. Caps Lock+. Caps Lock+Shift+.",
            "# Key\tBefore\tAfter"]
    out += [f"{format_key_level(sc, lv)}\t{format_text(a)}\t{format_text(b)}"
            for sc, lv, a, b in data.get("combos", [])]
    out += ["", "[settings]",
            "# extension key   x, Shift+x or none",
            "# nukta           added by the extension key after any other consonant",
            "# avagraha        typed by the a key right after one of the avagraha after characters"]
    if data["ext_sc"]:
        out.append("extension key\t" + ("Shift+x" if data.get("ext_shift") else "x"))
    else:
        out.append("extension key\tnone")
    out.append("nukta\t" + format_text(data.get("nukta")))
    if data.get("avagraha"):
        ava, after = data["avagraha"]
        out.append("avagraha\t" + format_text(ava))
        out.append("avagraha after\t" + " ".join(format_text(c) for c in after))
    return "\n".join(out) + "\n"


def path_of(lang: dict) -> str:
    return os.path.join(LAYOUTS, f"{lang['id'].lower()}.tsv")


def title_of(lang: dict) -> str:
    return f"{lang['english']} - {lang['name']}"


def main(argv) -> int:
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    from languages import LANGUAGES
    if argv[1:] not in (["check"], ["format"]):
        print(__doc__)
        return 2
    fix = argv[1] == "format"
    bad = 0
    for lang in LANGUAGES:
        p = path_of(lang)
        try:
            data = read(p)
        except (LayoutError, OSError) as e:
            print(e)
            bad += 1
            continue
        with open(p, encoding="utf-8-sig") as f:
            old = f.read()
        new = write(data, title_of(lang))
        if fix and old != new:
            with open(p, "w", encoding="utf-8", newline="\n") as f:
                f.write(new)
            print(f"{os.path.basename(p)}: written in the standard form")
            continue
        print(f"{os.path.basename(p)}: " + ("OK" if old == new else "readable, but not in the standard form"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
