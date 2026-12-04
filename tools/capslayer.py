"""D28: the Caps Lock layer instead of AltGr and Ctrl (developer 2026-12-02).

AltGr and Ctrl combinations clash with shortcuts of other programs, so no keyboard
types a letter there. Applied to every keyboard after its table is read:

1. Letters on AltGr / Shift+AltGr / Ctrl / Ctrl+Shift move to the Caps Lock row of the
   same key (AltGr / Ctrl -> Caps Lock, with Shift -> Caps Lock+Shift) when that place
   is free, else to another free Caps Lock place. A vowel with its matra on the two
   AltGr levels (ೠ / ೄ) becomes one Caps Lock vowel that follows the matra rule.
   Letters that are already on the keyboard elsewhere are just dropped.
2. Letters of the script's Unicode block that no key types yet are added to free Caps
   Lock places, on the key of the first letter of their Unicode name (ॻ GGA -> g);
   a vowel whose letter and sign are both missing becomes a Caps Lock vowel.

The developer's own Caps Lock letters (KLC SGCap rows) stay where they are.
"""
import unicodedata

SGCAP = 2  # KLC "SGCap" bit (tools/klc2table.py)

# The Unicode block of each script, by the block of the keyboard's consonants.
BLOCKS = [(0x0900, 0x097F), (0x0980, 0x09FF), (0x0A00, 0x0A7F), (0x0A80, 0x0AFF), (0x0B00, 0x0B7F),
          (0x0B80, 0x0BFF), (0x0C00, 0x0C7F), (0x0C80, 0x0CFF), (0x0D00, 0x0D7F)]

# Scan codes in the order free places are looked for after the named key.
LETTERS = {c: sc for c, sc in zip("qwertyuiopasdfghjklzxcvbnm",
                                  [0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                   0x1E, 0x1F, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
                                   0x2C, 0x2D, 0x2E, 0x2F, 0x30, 0x31, 0x32])}
ALPHA_ORDER = [LETTERS[c] for c in "abcdefghijklmnopqrstuvwxyz"]
OTHER_ORDER = [0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D,
               0x1A, 0x1B, 0x2B, 0x27, 0x28, 0x29, 0x33, 0x34, 0x35]
SLOT_STATE = {6: 0, 2: 0, 7: 1, 3: 1}  # AltGr/Ctrl -> Caps Lock, with Shift -> Caps Lock+Shift


def _printable(s):
    return bool(s) and all(ord(c) >= 0x20 for c in s)


def _name(c):
    return unicodedata.name(c, "")


def _vowel_pair(letter, sign):
    """True if `letter` is an independent vowel and `sign` its vowel sign (ೠ / ೄ)."""
    if not letter or not sign or len(letter) != 1 or len(sign) != 1:
        return False
    a, b = _name(letter), _name(sign)
    return " LETTER " in a and " VOWEL SIGN " in b and a.split(" LETTER ", 1)[1] == b.split(" VOWEL SIGN ", 1)[1]


def _mnemonic(c):
    """Key of the first Latin letter of the character's Unicode name (after LETTER / SIGN)."""
    n = _name(c)
    for marker in (" VOWEL SIGN ", " LETTER ", " SIGN ", " MARK ", " "):
        if marker in n:
            tail = n.split(marker, 1)[1]
            for word in tail.split():
                if word not in ("VOCALIC", "CANDRA", "SHORT", "LONG", "PRISHTHAMATRA", "HIGH", "LOW",
                                "INVERTED", "SPACING", "DOUBLE", "ABBREVIATION", "VEDIC", "ARCHAIC",
                                "MARWARI", "HEAVY", "COMBINING", "VERTICAL", "CIRCULAR", "DOT"):
                    ch = word[0].lower()
                    if ch in LETTERS:
                        return LETTERS[ch]
            break
    return None


def apply(data):
    keys = {k["sc"]: k for k in data["keys"]}
    data["vowels"] = list(data["vowels"])  # own copy (the KLC rules are module-level lists)
    vowel_at = {(sc, sh) for sc, sh, _, _ in data["vowels"]}

    def caps_of(k):
        st = k["by_state"]
        if k["cap"] & SGCAP:
            c = ((k["caps"] or []) + [None, None])[:2]
        else:
            c = [None, None]
        return c

    def free(k, slot):
        """A Caps Lock place that types nothing of its own yet."""
        if (k["sc"], 2 + slot) in vowel_at:
            return False
        c = caps_of(k)[slot]
        st = k["by_state"]
        if not (k["cap"] & SGCAP):
            return True
        if c is None:
            return True
        if c == st[slot]:
            return True
        # a vowel key whose Caps Lock row repeats the normal vowel or its matra
        for sc, sh, alone, matra in data["vowels"]:
            if sc == k["sc"] and sh == slot and c in (alone, matra):
                return True
        return False

    def present():
        have = set()
        for k in data["keys"]:
            for s in k["by_state"]:
                if s:
                    have.add(s)
            for s in caps_of(k) if k["cap"] & SGCAP else []:
                if s:
                    have.add(s)
        for _, _, alone, matra in data["vowels"]:
            have.add(alone)
            if matra:
                have.add(matra)
        for a, b in data.get("ext", []):
            have.add(b)
        if data.get("nukta"):
            have.add(data["nukta"])
        if data.get("avagraha"):  # typed by `a` after e / o (D2, D5): no key of its own
            have.add(data["avagraha"][0])
        return have

    def put(k, slot, text=None, vowel=None):
        st = k["by_state"]
        if not (k["cap"] & SGCAP):
            # becoming an SGCap key: the other place keeps typing the normal letter (or matra)
            c = []
            for i in (0, 1):
                v = next((m or a for sc, sh, a, m in data["vowels"] if sc == k["sc"] and sh == i), None)
                c.append(v if v is not None else st[i])
            k["caps"] = c
            k["cap"] |= SGCAP
        c = caps_of(k)
        if vowel:
            alone, matra = vowel
            data["vowels"].append((k["sc"], 2 + slot, alone, matra))
            vowel_at.add((k["sc"], 2 + slot))
            c[slot] = matra or alone  # the layout alone types the matra, as on other vowel keys
        else:
            c[slot] = text
        k["caps"] = c

    def place(item, prefer_sc, prefer_slot):
        """Puts the item on prefer_sc (preferred slot first), else the next free place."""
        order = []
        if prefer_sc in keys:
            order.append(prefer_sc)
        start = ALPHA_ORDER.index(prefer_sc) if prefer_sc in ALPHA_ORDER else 0
        order += ALPHA_ORDER[start:] + ALPHA_ORDER[:start] + OTHER_ORDER
        for sc in order:
            k = keys.get(sc)
            if not k:
                continue
            slots = [prefer_slot, 1 - prefer_slot] if sc == prefer_sc else [0, 1]
            for slot in slots:
                if free(k, slot):
                    put(k, slot, **item)
                    return sc, slot
        return None

    report = []
    # 1. AltGr / Ctrl letters -> Caps Lock
    moved = []
    for k in data["keys"]:
        st = k["by_state"]
        while len(st) < 8:
            st.append(None)
        if _vowel_pair(st[6], st[7]):
            moved.append(({"vowel": (st[6], st[7])}, k["sc"], 0, st[6] + " / " + st[7]))
            st[6] = st[7] = None
        for i in (6, 7, 2, 3):
            if _printable(st[i]):
                moved.append(({"text": st[i]}, k["sc"], SLOT_STATE[i], st[i]))
                st[i] = None
    for item, sc, slot, label in moved:
        have = present()
        if "text" in item and item["text"] in have:
            report.append(f"{label}: already on the keyboard, AltGr/Ctrl place removed")
            continue
        if "vowel" in item and item["vowel"][0] in have:
            report.append(f"{label}: already on the keyboard, AltGr place removed")
            continue
        where = place(item, sc, slot)
        report.append(f"{label}: moved to Caps Lock{'+Shift' if where and where[1] else ''} on scan 0x{where[0]:02X}"
                      if where else f"{label}: NO FREE PLACE")

    # 2. letters of the Unicode block that no key types yet
    block = None
    for k in data["keys"]:
        for s in k["by_state"][:2]:
            if s and len(s) == 1:
                for lo, hi in BLOCKS:
                    if lo <= ord(s) <= hi and unicodedata.category(s) == "Lo":
                        block = (lo, hi)
        if block:
            break
    added = []
    if block:
        have = present()
        missing = []
        for cp in range(block[0], block[1] + 1):
            c = chr(cp)
            cat = unicodedata.category(c)
            if not _name(c) or cat not in ("Lo", "Mn", "Mc", "Po", "So") or c in have:
                continue
            if unicodedata.decomposition(c):  # precomposed nukta letters: consonant + nukta key
                continue
            missing.append(c)
        signs, letters = {}, set()
        for c in missing:
            n = _name(c)
            if " VOWEL SIGN " in n:
                signs[n.split(" VOWEL SIGN ", 1)[1]] = c
            elif " LETTER " in n:
                letters.add(n.split(" LETTER ", 1)[1])
        used = set()
        for c in missing:
            if c in used:
                continue
            n = _name(c)
            item = {"text": c}
            label = c
            if " LETTER " in n and n.split(" LETTER ", 1)[1] in signs:
                s = signs[n.split(" LETTER ", 1)[1]]
                item = {"vowel": (c, s)}
                label = f"{c} / {s}"
                used.add(s)
            elif " VOWEL SIGN " in n and n.split(" VOWEL SIGN ", 1)[1] in letters:
                continue  # placed together with its letter
            used.add(c)
            sc = _mnemonic(c) or ALPHA_ORDER[0]
            where = place(item, sc, 0)
            added.append(f"{label} ({n.title()}): " + (
                f"Caps Lock{'+Shift' if where[1] else ''} on scan 0x{where[0]:02X}" if where else "NO FREE PLACE"))
    data["caps_report"] = report + added
    return data
