"""Checks of the keyboard files input/layouts/<id>.tsv: python tools/test_layouts.py"""
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import layoutfile as lf  # noqa: E402
from languages import LANGUAGES  # noqa: E402

DATA = {l["id"]: lf.read(lf.path_of(l)) for l in LANGUAGES}


def key(lang, name):
    sc = lf.KEYS[name][0]
    return next(k for k in DATA[lang]["keys"] if k["sc"] == sc)


def vowel(lang, name, level):
    sc = lf.KEYS[name][0]
    return next(((a, m) for s, sh, a, m in DATA[lang]["vowels"] if s == sc and sh == level), None)


class FileTest(unittest.TestCase):
    def test_every_language_has_its_file_in_standard_form(self):
        for l in LANGUAGES:
            with open(lf.path_of(l), encoding="utf-8-sig") as f:
                text = f.read()
            self.assertEqual(lf.write(DATA[l["id"]], lf.title_of(l)), text, l["id"])

    def test_every_key(self):
        for lang, d in DATA.items():
            self.assertEqual(len(d["keys"]), len(lf.KEYS), lang)

    def test_cells(self):
        self.assertIsNone(lf.parse_text("nothing"))
        self.assertEqual(lf.parse_text("್ U+200C"), "್‌")
        self.assertEqual(lf.parse_cell("ಆ / ಾ"), ("vowel", ("ಆ", "ಾ")))
        self.assertEqual(lf.parse_cell("ಅ / nothing"), ("vowel", ("ಅ", "")))
        self.assertEqual(lf.parse_cell("/"), ("text", "/"))
        self.assertEqual(lf.format_text(" "), "U+0020")

    def test_errors_name_the_line(self):
        with tempfile.TemporaryDirectory() as tmp:
            p = os.path.join(tmp, "x.tsv")
            with open(p, "w", encoding="utf-8") as f:
                f.write("[top row]\nq\tಟ\nfoo\tx\ty\n")
            with self.assertRaisesRegex(lf.LayoutError, "line 2"):
                lf.read(p)


class KannadaTest(unittest.TestCase):  # D8, D17, D20, D28 as in the former KLC rules
    def test_keys(self):
        self.assertEqual(key("KN", "z")["by_state"][:2], ["ಞ", "ಙ"])
        self.assertEqual(vowel("KN", "z", 2), ("ಌ", "ೢ"))
        self.assertEqual(key("KN", "x")["by_state"][1], "಼")      # Shift+X = nukta
        self.assertEqual(key("KN", "f")["by_state"][1], "್‌")  # visible halant
        self.assertEqual(key("KN", "`")["by_state"][:2], ["‘", "“"])   # D33: curly quotes
        self.assertEqual(key("KN", "`")["caps"], ["`", "~"])              # ASCII on Caps Lock
        self.assertEqual(key("KN", "'")["caps"], ["'", '"'])
        self.assertEqual(key("KN", "7")["by_state"][1], "&")
        self.assertEqual(key("KN", "6")["by_state"][1], "^")
        self.assertEqual(key("KN", "r")["caps"][0], "ಱ")
        self.assertEqual(vowel("KN", "a", 0), ("ಅ", ""))
        self.assertEqual(DATA["KN"]["avagraha"][0], "ಽ")
        self.assertEqual((DATA["KN"]["ext_sc"], DATA["KN"]["ext_shift"]), (lf.KEYS["x"][0], 1))

    def test_no_letter_on_two_keys(self):  # D8 (Caps Lock and Num . not counted)
        for lang in ("KN", "SA"):
            vowels = {(sc, sh): (a, m) for sc, sh, a, m in DATA[lang]["vowels"]}
            where = {}
            for k in DATA[lang]["keys"]:
                if lf.KEY_OF_SC[k["sc"]] == "Num.":
                    continue
                for st in (0, 1):
                    v = vowels.get((k["sc"], st))
                    for o in ([v[0]] + ([v[1]] if v[1] else [])) if v else [k["by_state"][st]]:
                        if o and o.strip():
                            where.setdefault(o, []).append((k["sc"], st))
            self.assertEqual({o: w for o, w in where.items() if len(w) > 1}, {}, lang)


if __name__ == "__main__":
    unittest.main()
