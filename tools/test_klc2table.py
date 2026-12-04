"""Step 1 check: python tools/test_klc2table.py"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import klc2table as k  # noqa: E402

ROOT = k.ROOT


def key(data, sc):
    return next(x for x in data["keys"] if x["sc"] == sc)


class KlcTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.kn = k.parse_klc(os.path.join(ROOT, "input", "Kannada.klc"))
        cls.sa = k.parse_klc(os.path.join(ROOT, "input", "Sanskrit.klc"))

    def test_e_key(self):
        e_kn = key(self.kn, 0x12)
        e_sa = key(self.sa, 0x12)
        self.assertEqual(e_kn["vk"], 0x45)
        self.assertEqual(e_kn["by_state"][0], "ೆ")
        self.assertEqual(e_sa["by_state"][0], "े")

    def test_shiftstates(self):
        self.assertEqual(self.kn["shiftstates"], [0, 1, 2, 6])
        self.assertEqual(self.sa["shiftstates"], [0, 1, 2, 3, 6, 7])

    def test_null_and_undef(self):
        s = key(self.kn, 0x1F)               # S: AltGr is %%
        self.assertEqual(s["by_state"][2], None)
        x = key(self.kn, 0x2D)               # X: Shift is a ligature (space + E)
        self.assertEqual(x["by_state"][1], " ಎ")

    def test_sgcap(self):
        two = key(self.kn, 0x03)
        self.assertEqual(two["cap"], k.SGCAP)
        self.assertEqual(two["caps"], ["೨", "@"])

    def test_ligatures(self):
        self.assertEqual(key(self.kn, 0x25)["by_state"][6], "ಕ್ಷ")  # AltGr+K
        self.assertEqual(key(self.kn, 0x1F)["by_state"][6], "ಶ್ರೀ")
        self.assertEqual(key(self.sa, 0x24)["by_state"][2], "ज्ञ")  # Ctrl+J
        self.assertEqual(key(self.sa, 0x25)["by_state"][3], "क्ष")  # Ctrl+Shift+K

    def test_kannada_no_duplicates(self):  # D8
        d = k.parse_klc(os.path.join(ROOT, "input", "Kannada.klc"))
        k.apply_overrides("kannada", d)
        self.assertEqual(k.duplicates("kannada", d), {})
        z = key(d, 0x2C)
        self.assertEqual(z["by_state"][0], "ಞ")
        self.assertEqual(z["by_state"][1], "ಙ")   # D17: Shift+Z = ಙ
        self.assertEqual(z["by_state"][6], "ಌ")   # D20: AltGr+Z = vocalic L
        self.assertEqual(z["by_state"][7], "ೢ")   # D20: Shift+AltGr+Z = sign vocalic L
        self.assertEqual(key(d, 0x2D)["by_state"][1], "಼")  # D20: Shift+X = nukta (layout)
        self.assertEqual(key(d, 0x21)["by_state"][1], "್‌")  # Shift+F visible halant
        self.assertEqual(key(d, 0x29)["by_state"][0], "`")
        self.assertEqual(key(d, 0x08)["by_state"][1], "&")         # Shift+7 = & (KaGaPa)
        self.assertEqual(key(d, 0x07)["by_state"][1], "^")         # Shift+6 = ^ (KaGaPa)
        self.assertEqual(key(d, 0x13)["by_state"][6], "ಱ")

    def test_sanskrit_no_duplicates(self):  # D8, D9
        d = k.parse_klc(os.path.join(ROOT, "input", "Sanskrit.klc"))
        k.apply_overrides("sanskrit", d)
        self.assertEqual(k.duplicates("sanskrit", d), {})

    def test_all_vowel_keys_exist(self):
        for name, data in (("kannada", self.kn), ("sanskrit", self.sa)):
            scs = {x["sc"] for x in data["keys"]}
            for sc, *_ in k.VOWELS[name]:
                self.assertIn(sc, scs)


if __name__ == "__main__":
    unittest.main()
