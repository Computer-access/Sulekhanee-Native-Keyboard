#include "engine.h"

namespace sulekhani {

namespace {
constexpr unsigned kScA = 0x1E;

bool IsNumpadVk(unsigned vk) { return vk >= 0x60 && vk <= 0x6F; }
}  // namespace

bool Engine::IsConsonant(char16_t c) {
    if (c < 0x0900 || c >= 0x0E00) return false;
    // The ten Indic blocks share one layout: consonants KA..HA at offset 0x15..0x39.
    const unsigned off = c & 0x7F;
    if (off >= 0x15 && off <= 0x39) return true;
    return (c >= 0x0958 && c <= 0x095F) || (c >= 0x0978 && c <= 0x097F) ||  // Devanagari extra
           (c >= 0x09DC && c <= 0x09DF) || c == 0x09F0 || c == 0x09F1 ||    // Bengali, Assamese ra/wa
           (c >= 0x0A59 && c <= 0x0A5E) ||                                    // Gurmukhi
           (c >= 0x0B5C && c <= 0x0B5F) || c == 0x0B71 ||                     // Odia
           (c >= 0x0C58 && c <= 0x0C5A) || c == 0x0CDE;                       // Telugu, Kannada
}

bool Engine::IsNukta(char16_t c) { return c >= 0x0900 && c < 0x0E00 && (c & 0x7F) == 0x3C; }

bool Engine::EndsWithConsonant(std::u16string_view before) const {
    if (before.empty()) return false;
    char16_t last = before.back();
    if (IsConsonant(last)) return true;
    // consonant + nukta still takes a matra
    return before.size() >= 2 && IsNukta(last) && IsConsonant(before[before.size() - 2]);
}

const KeyDef* Engine::FindKey(const KeyInput& key) const {
    if (key.extended) return nullptr;  // arrows, Delete, Num Enter, right Ctrl...
    for (size_t i = 0; i < layout_.keyCount; ++i) {
        const KeyDef& k = layout_.keys[i];
        if (k.sc != key.sc) continue;
        // Numpad keys share scan codes with navigation keys (NumLock off).
        if (IsNumpadVk(k.vk) && k.vk != key.vk) return nullptr;
        return &k;
    }
    return nullptr;
}

const VowelDef* Engine::FindVowel(unsigned sc, unsigned shift) const {
    for (size_t i = 0; i < layout_.vowelCount; ++i)
        if (layout_.vowels[i].sc == sc && layout_.vowels[i].shift == shift)
            return &layout_.vowels[i];
    return nullptr;
}

const char16_t* Engine::TableOutput(const KeyDef& k, const KeyInput& key) const {
    unsigned st = key.shift & 7;
    if (st <= 1 && key.capsLock) {
        if (k.cap & kSgCap) return k.caps[st];
        if (k.cap & kCapLok) st ^= kShift;
    }
    return k.out[st];
}

const CustomKey* Engine::FindCustom(const KeyInput& key) const {
    if (!custom_ || custom_->empty() || key.extended) return nullptr;
    const unsigned st = key.shift & 7;
    if (st != 0 && st != 1 && st != 6 && st != 7) return nullptr;  // Ctrl / Alt shortcuts stay
    for (const CustomKey& c : *custom_)
        if (c.sc == key.sc && c.state == st) return &c;
    return nullptr;
}

bool Engine::IsContextKey(const KeyInput& key) const {
    if (FindCustom(key)) return true;  // D21: my keys are written by the text service
    const KeyDef* k = FindKey(key);
    if (!k) return false;
    unsigned st = key.shift & 7;
    if (st > 1) return false;
    if (layout_.extSc && key.sc == layout_.extSc && st == layout_.extShift) return true;
    if (HasCombo(*k, key)) return true;  // D32: the text service replaces the character before
    return VowelFor(*k, key) != nullptr;
}

// The vowel of this key at its shift / Caps Lock state, or nullptr. With Caps Lock
// on, an SGCap key uses its own row: a Caps Lock vowel (VowelDef shift 2 / 3, D27),
// the normal vowel when that row repeats the normal letter, else no vowel.
const VowelDef* Engine::VowelFor(const KeyDef& k, const KeyInput& key) const {
    const unsigned st = key.shift & 7;
    if (st > 1) return nullptr;
    if (key.capsLock && (k.cap & kSgCap)) {
        if (const VowelDef* v = FindVowel(key.sc, 2 + st)) return v;
        // the Caps Lock row repeats the normal vowel (its letter or its matra)
        const VowelDef* n = FindVowel(key.sc, st);
        const char16_t* a = k.caps[st];
        if (n && a && a[0] &&
            (std::u16string_view(a) == n->standalone || (n->matra[0] && std::u16string_view(a) == n->matra)))
            return n;
        return nullptr;
    }
    unsigned eff = st;
    if (key.capsLock && (k.cap & kCapLok)) eff ^= kShift;
    return FindVowel(key.sc, eff);
}

// D32: level of a key press for key combinations (0 plain, 1 Shift, 2 / 3 with Caps Lock
// on a key that has its own Caps Lock row), or -1 for Ctrl / Alt.
static int ComboLevel(const KeyDef& k, const KeyInput& key) {
    const unsigned st = key.shift & 7;
    if (st > 1) return -1;
    return static_cast<int>(st) + ((key.capsLock && (k.cap & kSgCap)) ? 2 : 0);
}

bool Engine::HasCombo(const KeyDef& k, const KeyInput& key) const {
    const int level = ComboLevel(k, key);
    for (size_t i = 0; i < layout_.comboCount; ++i)
        if (layout_.combos[i].sc == key.sc && layout_.combos[i].level == level) return true;
    return false;
}

const ComboDef* Engine::ComboFor(const KeyDef& k, const KeyInput& key, std::u16string_view before) const {
    if (before.empty()) return nullptr;
    const int level = ComboLevel(k, key);
    for (size_t i = 0; i < layout_.comboCount; ++i) {
        const ComboDef& c = layout_.combos[i];
        const std::u16string_view b(c.before);
        if (c.sc == key.sc && c.level == level && !b.empty() && before.size() >= b.size() &&
            before.substr(before.size() - b.size()) == b)
            return &c;
    }
    return nullptr;
}

std::u16string Engine::LayoutText(const KeyInput& key) const {
    const KeyDef* k = FindKey(key);
    if (!k) return std::u16string();
    unsigned st = key.shift & 7;
    if ((st & kAlt) && !(st & kCtrl)) return std::u16string();
    if (const VowelDef* v = VowelFor(*k, key))  // the layout types the matra
        return std::u16string(v->matra[0] ? v->matra : v->standalone);
    const char16_t* t = TableOutput(*k, key);
    return t ? std::u16string(t) : std::u16string();
}

bool Engine::WouldHandle(const KeyInput& key) const {
    if (FindCustom(key)) return true;  // D21
    if (layoutAssist_) return IsContextKey(key);
    const KeyDef* k = FindKey(key);
    if (!k) return false;
    unsigned st = key.shift & 7;
    if ((st & kAlt) && !(st & kCtrl)) return false;  // Alt+key: menus, never ours
    if (st <= 1) {
        // D7: a plain space goes to the application as a real Space key, so
        // screen readers (typed words/characters) and app shortcuts see it.
        const char16_t* t = TableOutput(*k, key);
        if (t && t[0] == u' ' && t[1] == 0) return false;
        return true;                                  // every other plain/shift key of the layout
    }
    return TableOutput(*k, key) != nullptr;           // Ctrl / AltGr: only if defined
}

KeyResult Engine::OnKey(const KeyInput& key, std::u16string_view before) {
    KeyResult r;
    if (!WouldHandle(key)) {
        inherentA_ = false;
        return r;
    }
    r.handled = true;
    // D21: my keys. A vowel gives its matra after a consonant (D11), else its
    // standalone letter.
    if (const CustomKey* c = FindCustom(key)) {
        inherentA_ = false;
        r.text = (c->vowel && EndsWithConsonant(before)) ? c->matra : c->text;
        return r;
    }
    const KeyDef* kp = FindKey(key);
    if (!kp) {
        r.handled = false;
        return r;
    }
    const KeyDef& k = *kp;
    unsigned st = key.shift & 7;

    // D32: key combination (. after । = ॥): replaces the characters before the caret.
    if (const ComboDef* c = ComboFor(k, key, before)) {
        inherentA_ = false;
        r.deleteBefore = static_cast<unsigned>(std::u16string_view(c->before).size());
        r.text = c->after;
        return r;
    }

    // Extension key (chart languages: unshifted x, D14; Kannada: Shift+X as in KaGaPa,
    // D20): turns the character before the caret into its variant, or adds the
    // nukta after a consonant.
    if (layout_.extSc && key.sc == layout_.extSc && st == layout_.extShift) {
        inherentA_ = false;
        if (!before.empty()) {
            const char16_t last = before.back();
            for (size_t i = 0; i < layout_.extCount; ++i) {
                const ExtDef& e = layout_.ext[i];
                if (e.before[0] == last && e.before[1] == 0) {
                    r.deleteBefore = 1;
                    r.text = e.after;
                    return r;
                }
            }
            if (layout_.nukta && IsConsonant(last)) r.text = layout_.nukta;
        }
        return r;  // nothing to extend: the key writes nothing
    }

    // Vowel rule (R3.2, D1-D5) on the plain/shift layer. With Caps Lock on, an
    // SGCap key uses its own row, which may hold a vowel of its own (D27).
    {
        const unsigned eff = (st <= 1 && key.capsLock && (k.cap & kCapLok)) ? (st ^ kShift) : st;
        if (const VowelDef* v = VowelFor(k, key)) {
            bool wasInherent = inherentA_;
            inherentA_ = false;
            if (!wasInherent && layout_.avagraha && key.sc == kScA && eff == 0 && !before.empty() &&
                std::u16string_view(layout_.avagrahaAfter).find(before.back()) !=
                    std::u16string_view::npos) {
                r.text = layout_.avagraha;
                return r;
            }
            if (!wasInherent && EndsWithConsonant(before)) {
                r.text = v->matra;
                if (r.text.empty()) inherentA_ = true;  // `a`: nothing written
                return r;
            }
            r.text = v->standalone;
            return r;
        }
    }
    inherentA_ = false;
    if (const char16_t* t = TableOutput(k, key)) r.text = t;
    return r;
}

}  // namespace sulekhani
