"""Generate C++ key tables from MSKLC .klc files.

Usage:  python tools/klc2table.py            (writes generated/tables_*.h)

Reads input/Kannada.klc and input/Sanskrit.klc (UTF-16 LE), parses SHIFTSTATE,
LAYOUT (with -1 continuation rows for SGCap, %% = null, @ = dead key marker),
LIGATURE, and emits one header per product.  The vowel/matra rules of
docs/DECISIONS.md (D1, D2, D4, D5) are kept in VOWELS / AVAGRAHA below and are
emitted as a separate table; they override the KLC output only for those keys.
"""
from __future__ import annotations

import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

VK_NAMES = {
    "SPACE": 0x20, "DECIMAL": 0x6E,
    "OEM_1": 0xBA, "OEM_PLUS": 0xBB, "OEM_COMMA": 0xBC, "OEM_MINUS": 0xBD,
    "OEM_PERIOD": 0xBE, "OEM_2": 0xBF, "OEM_3": 0xC0, "OEM_4": 0xDB,
    "OEM_5": 0xDC, "OEM_6": 0xDD, "OEM_7": 0xDE, "OEM_8": 0xDF, "OEM_102": 0xE2,
    "ABNT_C1": 0xC1, "ABNT_C2": 0xC2,
}
for _c in "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ":
    VK_NAMES[_c] = ord(_c)

# KLC "Cap" column bits
CAPLOK, SGCAP, CAPLOKALTGR = 1, 2, 4

UNDEF = None   # -1 : no output for this shift state
NULLCH = ""    # %% : key produces nothing


def vk_code(name: str) -> int:
    if name not in VK_NAMES:
        raise ValueError(f"unknown VK name {name!r}")
    return VK_NAMES[name]


def parse_char(tok: str):
    """Return None for -1, '' for %%, else the character string."""
    if tok == "-1":
        return UNDEF
    if tok == "%%":
        return NULLCH
    dead = tok.endswith("@") and len(tok) > 1
    if dead:
        tok = tok[:-1]
        print(f"warning: dead key {tok} treated as a plain character", file=sys.stderr)
    if len(tok) == 1:
        return tok
    return chr(int(tok, 16))


def strip_comment(line: str) -> str:
    i = line.find("//")
    if i >= 0:
        line = line[:i]
    i = line.find(";")
    if i >= 0:
        line = line[:i]
    return line.strip()


SECTIONS = {"KBD", "COPYRIGHT", "COMPANY", "LOCALENAME", "LOCALEID", "VERSION",
            "ATTRIBUTES", "SHIFTSTATE", "LAYOUT", "DEADKEY", "LIGATURE", "KEYNAME",
            "KEYNAME_EXT", "KEYNAME_DEAD", "DESCRIPTIONS", "LANGUAGENAMES", "ENDKBD"}


def parse_klc(path: str) -> dict:
    with open(path, encoding="utf-16") as f:
        lines = f.read().replace("\r\n", "\n").split("\n")

    shiftstates: list[int] = []
    keys: list[dict] = []
    ligatures: list[tuple[int, int, str]] = []
    section = None
    last_key = None
    for raw in lines:
        line = strip_comment(raw)
        if not line:
            continue
        head = line.split()[0]
        if head in SECTIONS:
            section = head
            continue
        f = line.split()
        if section == "SHIFTSTATE":
            shiftstates.append(int(f[0]))
        elif section == "LAYOUT":
            if f[0] == "-1":
                # SGCap continuation: "-1 -1 0 <state0> <state1>"
                if last_key is None:
                    raise ValueError("continuation row without key")
                last_key["caps"] = [parse_char(t) for t in f[3:]]
                continue
            sc = int(f[0], 16)
            vk = vk_code(f[1])
            capf = f[2]
            cap = SGCAP if capf == "SGCap" else int(capf)
            outs = [parse_char(t) for t in f[3:3 + len(shiftstates)]]
            last_key = {"sc": sc, "vk": vk, "cap": cap, "outs": outs, "caps": None}
            keys.append(last_key)
        elif section == "LIGATURE":
            vk = vk_code(f[0])
            col = int(f[1])
            text = "".join(chr(int(t, 16)) for t in f[2:])
            ligatures.append((vk, col, text))
    # apply ligatures: Mod# is a column index into SHIFTSTATE
    for vk, col, text in ligatures:
        k = next(k for k in keys if k["vk"] == vk)
        k["outs"][col] = text
    by_state = []
    for k in keys:
        o = [UNDEF] * 8
        for col, st in enumerate(shiftstates):
            if col < len(k["outs"]):
                o[st] = k["outs"][col]
        k["by_state"] = o
    return {"shiftstates": shiftstates, "keys": keys, "ligatures": ligatures}


# ---------------------------------------------------------------------------
# Vowel rules from docs/DECISIONS.md.  (scan code, shift, standalone, matra)
# matra '' means "inherent a": nothing is written after a consonant.
SC_A, SC_I, SC_U, SC_E, SC_O, SC_V, SC_Y = 0x1E, 0x17, 0x16, 0x12, 0x18, 0x2F, 0x15
SC_R, SC_F, SC_X = 0x13, 0x21, 0x2D

VOWELS = {
    # D4 (Kannada)
    "kannada": [
        (SC_A, 0, "ಅ", ""),
        (SC_A, 1, "ಆ", "ಾ"),
        (SC_I, 0, "ಇ", "ಿ"),
        (SC_I, 1, "ಈ", "ೀ"),
        (SC_U, 0, "ಉ", "ು"),
        (SC_U, 1, "ಊ", "ೂ"),
        (SC_E, 0, "ಎ", "ೆ"),
        (SC_E, 1, "ಏ", "ೇ"),
        (SC_O, 0, "ಒ", "ೊ"),
        (SC_O, 1, "ಓ", "ೋ"),
        (SC_V, 1, "ಔ", "ೌ"),   # D3: Shift+V = AU
        (SC_Y, 1, "ಐ", "ೈ"),   # D3: Shift+Y = AI
        (SC_R, 1, "ಋ", "ೃ"),   # D10: Shift+R = vocalic R
        # D17: Shift+F is the visible halant now (EXTRAS); ೠ ೄ are on AltGr+F
        # D20: Shift+X is KaGaPa's special key (EXT below); ಌ ೢ are on AltGr+Z
    ],
    # D1 (Sanskrit / Devanagari)
    "sanskrit": [
        (SC_A, 0, "अ", ""),
        (SC_A, 1, "आ", "ा"),
        (SC_I, 0, "इ", "ि"),
        (SC_I, 1, "ई", "ी"),
        (SC_U, 0, "उ", "ु"),
        (SC_U, 1, "ऊ", "ू"),
        (SC_E, 0, "ए", "े"),
        (SC_E, 1, "ऎ", "ॆ"),   # D9: short e (ऐ is on Shift+Y)
        (SC_O, 0, "ओ", "ो"),
        (SC_O, 1, "ऒ", "ॊ"),   # D9: short o (औ is on Shift+V)
        (SC_Y, 1, "ऐ", "ै"),   # D3: Shift+Y = AI (as in the KLC)
        (SC_V, 1, "औ", "ौ"),   # D3: Shift+V = AU (as in the KLC)
        (SC_R, 1, "ऋ", "ृ"),   # D10: Shift+R = vocalic R
        (SC_F, 1, "ॠ", "ॄ"),   # D10: Shift+F = vocalic RR
        (SC_X, 1, "ऌ", "ॢ"),   # D10: Shift+X = vocalic L
    ],
}

# D6: old standalone-vowel keys of the KLC go back to plain punctuation.
# scan code -> (unshifted, shifted); the Caps Lock (SGCap) row is dropped too.
SC_SEMI, SC_QUOTE, SC_LBR, SC_RBR, SC_COMMA, SC_PERIOD = 0x27, 0x28, 0x1A, 0x1B, 0x33, 0x34
OVERRIDES = {
    "kannada": {
        SC_SEMI: (";", ":"),      # was ಇ ಈ
        SC_QUOTE: ("'", '"'),     # was ಉ ಊ
        SC_LBR: ("[", "{"),       # was ಒ ಓ
        SC_RBR: ("]", "}"),       # was ಔ, nukta
        SC_COMMA: (",", "<"),     # Shift was ಏ
        SC_PERIOD: (".", ">"),    # Shift was ಐ
        0x35: ("/", "?"),         # D17: / was ಙ (now Shift+Z)
        0x29: ("`", "~"),         # D17: ` ~ free (were ZWJ+virama / virama+ZWNJ)
    },
    "sanskrit": {
        SC_SEMI: (";", ":"),      # was इ ई
        SC_QUOTE: ("'", '"'),     # was उ ऊ
        SC_LBR: ("[", "{"),       # was ऋ (moved to Shift+F); AltGr ॎ kept
        SC_RBR: ("]", "}"),       # was ॠ (moved to AltGr+F); AltGr ॏ kept
        SC_COMMA: (",", "<"),     # Shift was ओ (AltGr ऎ ऍ kept)
    },
}

# D2 / D5: key `a` right after one of these characters writes the avagraha.
AVAGRAHA = {
    "kannada": ("ಽ", "ಎಏಒಓೆೇೊೋ"),
    "sanskrit": ("ऽ", "एओेो"),
}

SCRIPT = {"kannada": "Script::Kannada", "sanskrit": "Script::Devanagari"}

# D20: extension key, as KaGaPa Nudi's Shift+X ("ವಿಶೇಷ"): right after a character
# in `ext` it replaces it (ೃ -> ೄ), after any other consonant it adds the nukta,
# otherwise it writes nothing. sc / shift = the key.
EXT = {
    "kannada": {"sc": SC_X, "shift": 1, "ext": [("ೃ", "ೄ")], "nukta": "಼"},
}


def cstr(s) -> str:
    if s is None:
        return "nullptr"
    # \uXXXX takes exactly four digits, so it is safe next to any following char.
    def esc(c: str) -> str:
        if c in '"\\':
            return "\\" + c
        if ord(c) > 0x7E:
            return f"\\u{ord(c):04X}"
        return c
    return 'u"' + "".join(esc(c) for c in s) + '"'


def emit_header(name: str, data: dict) -> str:
    ident = name.upper()
    out = [
        "// GENERATED by tools/klc2table.py from input/%s.klc and docs/DECISIONS.md."
        % name.capitalize(),
        "// Do not edit by hand.",
        "#pragma once",
        '#include "layout.h"',
        "",
        f"namespace sulekhani::{name} {{",
        "",
        "inline const KeyDef kKeys[] = {",
    ]
    for k in data["keys"]:
        outs = ", ".join(cstr(x) for x in k["by_state"])
        caps = k["caps"] or [None, None]
        caps = (caps + [None, None])[:2]
        out.append(f"    {{0x{k['sc']:02X}, 0x{k['vk']:02X}, {k['cap']}, {{{outs}}}, "
                   f"{{{cstr(caps[0])}, {cstr(caps[1])}}}}},")
    out.append("};")
    out.append("")
    out.append("inline const VowelDef kVowels[] = {")
    for sc, sh, alone, matra in VOWELS[name]:
        out.append(f"    {{0x{sc:02X}, {sh}, {cstr(alone)}, {cstr(matra)}}},")
    out.append("};")
    out.append("")
    ava, after = AVAGRAHA[name]
    out.append("inline const LayoutDef kLayout = {")
    out.append(f"    {SCRIPT[name]},")
    out.append("    kKeys, sizeof(kKeys) / sizeof(kKeys[0]),")
    out.append("    kVowels, sizeof(kVowels) / sizeof(kVowels[0]),")
    out.append(f"    {cstr(ava)}, {cstr(after)},")
    out.append("};")
    out.append("")
    out.append(f"}}  // namespace sulekhani::{name}")
    out.append("")
    return "\n".join(out)


# D8: no character on two keys; freed places and empty AltGr places get the
# Kannada characters that had no key. (scan code, shift state) -> text, None = nothing.
# Shift states: 0 plain, 1 Shift, 6 AltGr, 7 Shift+AltGr.
EXTRAS = {
    "kannada": {
        (0x2C, 0): "ಞ",   # Z: ಞ (was ಆ, also on Shift+A)
        (0x2C, 1): "\u0C99",   # D17: Shift+Z = ಙ (developer's chart)
        (0x2C, 6): "\u0C8C",   # D20: AltGr+Z = ಌ vocalic L (was Shift+X; nukta is on Shift+X now)
        (0x2C, 7): "\u0CE2",   # D20: Shift+AltGr+Z = ೢ vowel sign vocalic L
        (0x21, 1): "\u0CCD\u200C",  # D17: Shift+F = visible halant (virama + ZWNJ); f joins
        (0x08, 1): "&",        # D17: Shift+7 = & as in KaGaPa Nudi (avagraha: a after ಎ/ಏ/ಒ/ಓ, D5)
        (0x07, 1): "^",        # D17: Shift+6 = ^ as in KaGaPa Nudi (& moved to Shift+7)
        (0x2D, 6): "\u0CE1",   # D17: AltGr+X = ೡ vocalic LL (was AltGr+F)
        (0x2D, 7): "\u0CE3",   # D17: Shift+AltGr+X = ೣ
        (0x2D, 1): "಼",   # D20: Shift+X = nukta (KaGaPa special key, see EXT; the layout alone types nukta)
        (0x27, 6): None,       # AltGr+; was ';' (also on ;)
        (0x28, 6): None,       # AltGr+' was "'" (also on ')
        (0x13, 6): "ಱ",   # AltGr+R: ಱ
        (0x13, 7): None,       # Shift+AltGr+R: free (ೄ is the matra of Shift+F, D10)
        (0x21, 6): "\u0CE0",   # D17: AltGr+F = ೠ vocalic RR (was Shift+F)
        (0x21, 7): "\u0CC4",   # D17: Shift+AltGr+F = ೄ vowel sign vocalic RR
        (0x26, 6): "ೞ",   # AltGr+L: ೞ
        (0x26, 7): None,       # Shift+AltGr+L: free (ೢ is the matra of Shift+X, D10)
        (0x32, 6): "ಁ",   # AltGr+M: ಁ candrabindu (Shift+M = ಂ)
        (0x23, 6): "ೱ",   # AltGr+H: ೱ jihvamuliya (Shift+H = ಃ)
        (0x23, 7): "ೲ",   # Shift+AltGr+H: ೲ upadhmaniya
        (0x31, 6): "ೝ",   # AltGr+N: ೝ nakaara pollu
        (0x34, 6): "।",   # AltGr+.: । danda
        (0x34, 7): "॥",   # Shift+AltGr+.: ॥ double danda
    },
    # Same changes as Kannada (developer 2026-11-26), Devanagari letters.
    "sanskrit": {
        (0x2C, 0): "ञ",   # Z: ञ (was आ, also on Shift+A)
        (0x2C, 1): "़",   # Shift+Z: nukta (was ञ)
        (0x29, 1): "्‌",  # Shift+`: virama + ZWNJ (nukta moved to Shift+Z), as Kannada
        (0x2D, 1): "ऌ",   # Shift+X: ऌ vocalic L (was ए, also on e)
        (0x13, 6): "ऱ",   # AltGr+R: ऱ
        (0x13, 7): None,       # Shift+AltGr+R: free (ॄ is the matra of Shift+F, D10)
        # Shift+F: ॠ / ॄ (D10, vowel table); ऋ / ृ on Shift+R
        (0x21, 6): "\u0961",   # AltGr+F: ॡ vocalic LL
        (0x21, 7): "\u0963",   # Shift+AltGr+F: ॣ vowel sign vocalic LL
        (0x1B, 7): None,       # Shift+AltGr+]: ॡ moved to Shift+AltGr+F
        (0x26, 6): "ऴ",   # AltGr+L: ऴ
        (0x26, 7): None,       # Shift+AltGr+L: free (ॢ is the matra of Shift+X, D10)
        (0x23, 6): "ᳵ",   # AltGr+H: ᳵ jihvamuliya (Shift+H = ः)
        (0x23, 7): "ᳶ",   # Shift+AltGr+H: ᳶ upadhmaniya
        (0x33, 6): None,       # AltGr+,: ऎ is now on Shift+E (D9)
    },
}


def apply_overrides(name: str, data: dict) -> None:
    for sc, (plain, shifted) in OVERRIDES[name].items():
        k = next(k for k in data["keys"] if k["sc"] == sc)
        k["by_state"][0] = plain
        k["by_state"][1] = shifted
        k["cap"] = 0
        k["caps"] = None
    for (sc, st), text in EXTRAS[name].items():
        k = next(k for k in data["keys"] if k["sc"] == sc)
        k["by_state"][st] = text
        if st <= 1 and k["caps"]:
            # Caps Lock row: the new character replaces the old one there too
            k["caps"] = (k["caps"] + [None, None])[:2]
            k["caps"][st] = text


def duplicates(name: str, data: dict) -> dict:
    """Characters reachable from more than one key (Caps Lock and numpad not counted)."""
    vowels = {(sc, sh): (a, m) for sc, sh, a, m in VOWELS[name]}
    where: dict = {}
    for k in data["keys"]:
        if k["vk"] == 0x6E:          # numpad '.' is expected to repeat '.'
            continue
        for st in range(8):
            if (k["sc"], st) in vowels:
                a, m = vowels[(k["sc"], st)]
                outs = [a] + ([m] if m else [])
            else:
                o = k["by_state"][st]
                outs = [o] if o else []
            for o in outs:
                if o.strip():
                    where.setdefault(o, []).append((k["sc"], st))
    return {o: w for o, w in where.items() if len(w) > 1}


def main() -> int:
    gen = os.path.join(ROOT, "generated")
    os.makedirs(gen, exist_ok=True)
    for name, klc in (("kannada", "Kannada.klc"), ("sanskrit", "Sanskrit.klc")):
        data = parse_klc(os.path.join(ROOT, "input", klc))
        apply_overrides(name, data)
        text = emit_header(name, data)
        with open(os.path.join(gen, f"tables_{name}.h"), "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print(f"generated/tables_{name}.h: {len(data['keys'])} keys, "
              f"{len(data['ligatures'])} ligatures")
    return 0


if __name__ == "__main__":
    sys.exit(main())
