// Nudi / Baraha Kannada to Unicode: a port of ASCII2Unicode by Aravinda VK
// (https://github.com/aravindavk/ascii2unicode, GPL-3.0-or-later), see legacy.h.
#include "legacy.h"

#include <unordered_map>

namespace sulekhani::editor {

namespace {

constexpr char16_t kHalant = 0x0CCD;
constexpr char16_t kZwj = 0x200D;

struct Pair {
    const char16_t* from;
    const char16_t* to;
};

// Letters: a run of legacy characters and the Unicode they stand for.
const Pair kMapping[] = {
#include "legacy_kn_map.inc"
};

// Consonant below the line (vattakshara): the legacy code and its consonant.
const Pair kVattakshara[] = {
    {u"Ì", u"ಕ"}, {u"Í", u"ಖ"}, {u"Î", u"ಗ"}, {u"Ï", u"ಘ"},
    {u"Õ", u"ಞ"}, {u"Ñ", u"ಚ"}, {u"Ò", u"ಛ"}, {u"Ó", u"ಜ"},
    {u"Ô", u"ಝ"}, {u"Ö", u"ಟ"}, {u"×", u"ಠ"}, {u"Ø", u"ಡ"},
    {u"Ù", u"ಢ"}, {u"Ú", u"ಣ"}, {u"Û", u"ತ"}, {u"Ü", u"ಥ"},
    {u"Ý", u"ದ"}, {u"Þ", u"ಧ"}, {u"ß", u"ನ"}, {u"à", u"ಪ"},
    {u"á", u"ಫ"}, {u"â", u"ಬ"}, {u"ã", u"ಭ"}, {u"ä", u"ಮ"},
    {u"å", u"ಯ"}, {u"æ", u"ರ"}, {u"è", u"ಲ"}, {u"é", u"ವ"},
    {u"ê", u"ಶ"}, {u"ë", u"ಷ"}, {u"ì", u"ಸ"}, {u"í", u"ಹ"},
    {u"î", u"ಳ"}, {u"ç", u"ರ"},
    {u"Ð", u"ಙ"},  // D38: between Ï (ಘ) and Ñ (ಚ), as the font orders them
};

constexpr char16_t kArkavattu = 0x00F0;  // ð: ra written above the next consonant

bool IsDependent(char16_t c) {
    switch (c) {
    case 0x0CCD: case 0x0CBE: case 0x0CBF: case 0x0CC0: case 0x0CC1: case 0x0CC2: case 0x0CC3:
    case 0x0CC6: case 0x0CC7: case 0x0CC8: case 0x0CCA: case 0x0CCB: case 0x0CCC:
        return true;
    default:
        return false;
    }
}

bool IsIgnored(char16_t c) { return c == 0x00F6 || c == 0x00F7; }  // ö ÷: spacing only

bool IsConsonant(char16_t c) { return (c >= 0x0C95 && c <= 0x0CB9) || c == 0x0CDE; }

// D38: a vowel sign or halant glyph written after a consonant whose full form has no
// stem of its own in the table (ಙ ಞ ಜ ಬ ಲ ಮ ಯ ಝ ಱ ೞ, or a letter typed out of order):
// the sign alone. À (the stem's "a" part) after a consonant or a sign adds nothing.
bool LooseSign(char16_t c, std::u16string* op) {
    if (op->empty()) return false;
    const char16_t last = op->back();
    if (c == 0x00C0) return IsConsonant(last) || IsDependent(last);  // À: dropped
    if (!IsConsonant(last)) return false;
    char16_t sign = 0;
    switch (c) {
    case 0x00EF: sign = 0x0CCD; break;  // ï halant
    case 0x00C1: sign = 0x0CBE; break;  // Á aa
    case 0x00C2: sign = 0x0CBF; break;  // Â i
    case 0x00C9: sign = 0x0CC6; break;  // É e
    case 0x00CB: sign = 0x0CCC; break;  // Ë au
    default: return false;
    }
    op->push_back(sign);
    return true;
}

// A vowel sign whose glyph is drawn in parts: the part, the sign it gives alone, and the
// sign it makes together with the sign before it.
bool BrokenCase(char16_t c, std::u16string* op) {
    char16_t alone = 0;
    char16_t last = op->empty() ? 0 : op->back();
    char16_t joined = 0;
    switch (c) {
    case 0x00C3:  // Ã
        alone = 0x0CC0;
        if (last == 0x0CBF) joined = 0x0CC0;
        else if (last == 0x0CC6) joined = 0x0CC7;
        else if (last == 0x0CCA) joined = 0x0CCB;
        break;
    case 0x00C4: alone = 0x0CC1; break;  // Ä
    case 0x00C6:                         // Æ
        alone = 0x0CC2;
        if (last == 0x0CC6) joined = 0x0CCA;
        break;
    case 0x00C8: alone = 0x0CC3; break;  // È
    case 0x00F8: alone = 0x0CC3; break;  // ø: the same sign under a vattakshara (D38)
    case 0x00C5: alone = 0x0CC1; break;  // Å: u of ಪ ಫ ವ, also after a vattakshara (ಪ್ಪು, D38)
    case 0x00C7:                         // Ç: uu of ಪ ಫ ವ (ವೊ = ªÉÇ)
        alone = 0x0CC2;
        if (last == 0x0CC6) joined = 0x0CCA;
        break;
    case 0x00CA:                         // Ê
        alone = 0x0CC8;
        if (last == 0x0CC6) joined = 0x0CC8;
        break;
    default:
        return false;
    }
    if (joined) op->back() = joined;
    else op->push_back(alone);
    return true;
}

class Converter {
public:
    Converter() {
        for (const Pair& p : kMapping) map_.emplace(p.from, p.to);
        for (const Pair& p : kVattakshara) vatt_.emplace(p.from[0], p.to[0]);
    }

    std::u16string Word(std::u16string_view word) const {
        std::u16string op;
        size_t i = 0;
        while (i < word.size()) {
            if (IsIgnored(word[i])) {
                ++i;
                continue;
            }
            i += 1 + Find(&op, word, i);
        }
        return op;
    }

private:
    // Longest legacy run (up to 5 characters) at pos; returns the extra characters used.
    size_t Find(std::u16string* op, std::u16string_view txt, size_t pos) const {
        const size_t remaining = txt.size() - pos;
        const size_t maxLen = remaining < 5 ? remaining - 1 : 4;
        for (size_t i = maxLen + 1; i-- > 0;) {
            auto it = map_.find(std::u16string(txt.substr(pos, i + 1)));
            if (it != map_.end()) {
                // a halant before a full letter: keep it visible with ZWJ (ಗ್ರಿಡ್‍ಗೆ)
                if (!op->empty() && op->back() == kHalant) op->push_back(kZwj);
                *op += it->second;
                return i;
            }
        }
        const char16_t c = txt[pos];
        if (c == kArkavattu) {
            Arkavattu(op);
        } else if (auto v = vatt_.find(c); v != vatt_.end()) {
            Vattakshara(op, v->second);
        } else if (!BrokenCase(c, op) && !LooseSign(c, op)) {
            op->push_back(c);
        }
        return 0;
    }

    // ತಿಮ್ಮಿ is stored as ತಿ ಮಿ + ma below: the vowel sign moves after halant + consonant.
    static void Vattakshara(std::u16string* op, char16_t consonant) {
        if (!op->empty() && IsDependent(op->back())) {
            const char16_t sign = op->back();
            op->back() = kHalant;
            op->push_back(consonant);
            op->push_back(sign);
        } else {
            op->push_back(kHalant);
            op->push_back(consonant);
        }
    }

    // ವರ್ಷ is stored as ವ ಷ + ra above: ra + halant goes before the consonant, and before
    // the whole conjunct when the consonant has vattaksharas (ಕಾರ್ಯ, ಸಾಮರ್ಥ್ಯ: ರ್ಥ್ಯ, D38).
    static void Arkavattu(std::u16string* op) {
        size_t n = op->size();
        if (n >= 1 && IsDependent((*op)[n - 1])) --n;  // the vowel sign (or halant) stays last
        if (n == 0 || !IsConsonant((*op)[n - 1])) {
            op->insert(n, u"\u0CB0\u0CCD");
            return;
        }
        size_t start = n - 1;
        while (start >= 2 && (*op)[start - 1] == kHalant && IsConsonant((*op)[start - 2])) start -= 2;
        op->insert(start, u"\u0CB0\u0CCD");
    }

    std::unordered_map<std::u16string, std::u16string> map_;
    std::unordered_map<char16_t, char16_t> vatt_;
};

bool IsSeparator(char16_t c) {
    return c == u' ' || c == u'\t' || c == u'\r' || c == u'\n' || c == 0x00A0;  // A0: no-break space
}

// D38: what the same legacy text looks like after other programs touched it.
void Normalize(std::u16string* text) {
    std::u16string out;
    out.reserve(text->size());
    for (char16_t c : *text) {
        if (c >= 0xF020 && c <= 0xF0FF) c = static_cast<char16_t>(c - 0xF000);  // symbol font
        if (c == 0x03BC) c = 0x00B5;  // Greek mu: µ after Unicode compatibility folding
        const char16_t last = out.empty() ? 0 : out.back();
        if ((c == 0x00C0 || c == 0x00C9) && c == last) continue;  // ÀÀ, ÉÉ typed twice
        if (c == 0x00C0 && last == 0x00C9) continue;              // É À: À adds nothing
        out.push_back(c);
    }
    text->swap(out);
}

}  // namespace

std::u16string KannadaLegacyToUnicode(std::u16string_view input) {
    static const Converter conv;
    std::u16string text(input);
    Normalize(&text);
    std::u16string out;
    out.reserve(text.size() + text.size() / 4);
    size_t i = 0;
    while (i < text.size()) {
        if (IsSeparator(text[i])) {
            out.push_back(text[i++]);
            continue;
        }
        size_t j = i;
        while (j < text.size() && !IsSeparator(text[j])) ++j;
        out += conv.Word(std::u16string_view(text).substr(i, j - i));
        i = j;
    }
    return out;
}

std::u16string Cp1252ToUnicode(std::string_view bytes) {
    // 0x80..0x9F; 0 = undefined in Windows-1252 (kept as the C1 control of the same value)
    static const char16_t kHigh[32] = {
        0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
        0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178};
    std::u16string out;
    out.reserve(bytes.size());
    for (unsigned char b : bytes) {
        if (b >= 0x80 && b < 0xA0 && kHigh[b - 0x80]) out.push_back(kHigh[b - 0x80]);
        else out.push_back(static_cast<char16_t>(b));
    }
    return out;
}

std::u16string IndicDigitsToAscii(std::u16string_view text) {
    std::u16string out(text);
    for (char16_t& c : out) {
        const unsigned off = c & 0x7F;
        if (c >= 0x0900 && c < 0x0E00 && off >= 0x66 && off <= 0x6F) c = static_cast<char16_t>(u'0' + off - 0x66);
    }
    return out;
}

std::u16string AsciiDigitsToScript(std::u16string_view text, char16_t zero) {
    std::u16string out(text);
    for (char16_t& c : out)
        if (c >= u'0' && c <= u'9') c = static_cast<char16_t>(zero + (c - u'0'));
    return out;
}

}  // namespace sulekhani::editor
