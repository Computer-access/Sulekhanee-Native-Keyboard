// More legacy font encodings to Unicode: Kruti Dev 010 (Hindi, Marathi, Sanskrit),
// Bamini (Tamil) and Bijoy / SutonnyMJ (Bengali). Pure C++17, no Windows headers.
//
// The glyph tables (legacy_more_map.inc) and the reordering steps are a C++ port of the
// npm package legacy-fonts-to-unicode 1.0.0 by Osama Mumtaz (licence "MIT AND
// Apache-2.0"), which in turn credits:
//   - Kruti Dev: @bharattype/hindi-transliteration 1.0.1, MIT, Copyright (c) 2026
//     BharatType, https://github.com/bharattype/bharattype-hindi-transliteration
//   - Bamini: aril (aril-core, encodings/bamini.rs) by Sanjaiyan Parthipan,
//     https://github.com/digital-tamil/aril, MIT OR Apache-2.0, used under MIT
//   - Bijoy: bijoy2unicode 1.0.2, MIT, Copyright (c) 2026 Md. Jehad (Jehadur Rahman
//     Emran); unicode2ascii 1.1.0, MIT, Copyright (c) 2024 Md. Nimuzzaman;
//     @codesigntheory/bnbijoy2unicode 1.3.0 by Utsob Roy, MIT
//
// MIT License text of those projects:
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy of this
//   software and associated documentation files (the "Software"), to deal in the
//   Software without restriction, including without limitation the rights to use, copy,
//   modify, merge, publish, distribute, sublicense, and/or sell copies of the Software,
//   and to permit persons to whom the Software is furnished to do so, subject to the
//   following conditions:
//
//   The above copyright notice and this permission notice shall be included in all
//   copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
//   INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
//   PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
//   HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
//   CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
//   OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
#include "legacy.h"

#include <cstddef>
#include <map>
#include <vector>

namespace sulekhani::editor {

namespace {

struct LegacyPair {
    const char16_t* from;
    const char16_t* to;
};

#include "legacy_more_map.inc"

template <class T, std::size_t N>
constexpr std::size_t Count(const T (&)[N]) { return N; }

// Text that Word keeps in a symbol font (U+F020..U+F0FF), or that was read as Latin-1
// (C1 controls U+0080..U+009F), back to what Windows-1252 shows.
std::u16string NormalizeLegacyInput(std::u16string_view in) {
    std::u16string out;
    out.reserve(in.size());
    for (char16_t c : in) {
        if (c >= 0xF020 && c <= 0xF0FF) c = static_cast<char16_t>(c - 0xF000);
        if (c >= 0x80 && c < 0xA0) {
            const char b = static_cast<char>(c);
            const std::u16string m = Cp1252ToUnicode(std::string_view(&b, 1));
            c = m[0];
        }
        out.push_back(c);
    }
    return out;
}

void ReplaceAll(std::u16string& text, std::u16string_view find, std::u16string_view with) {
    if (find.empty()) return;
    std::size_t pos = text.find(find.data(), 0, find.size());
    if (pos == std::u16string::npos) return;
    std::u16string out;
    out.reserve(text.size());
    std::size_t last = 0;
    while (pos != std::u16string::npos) {
        out.append(text, last, pos - last);
        out.append(with);
        last = pos + find.size();
        pos = text.find(find.data(), last, find.size());
    }
    out.append(text, last, std::u16string::npos);
    text.swap(out);
}

// ---- A small NFC for the scripts these converters write -------------------------------

int CombiningClass(char16_t c) {
    switch (c) {
        case 0x093C: case 0x09BC: case 0x0A3C: case 0x0ABC: case 0x0B3C: case 0x0CBC: return 7;
        case 0x094D: case 0x09CD: case 0x0A4D: case 0x0ACD: case 0x0B4D: case 0x0BCD:
        case 0x0C4D: case 0x0CCD: case 0x0D4D: return 9;
        case 0x0951: case 0x0953: case 0x0954: return 230;
        case 0x0952: return 220;
        default: return 0;
    }
}

struct Decomp {
    char16_t c, a, b;
};
// Canonical decompositions in the Devanagari, Bengali and Tamil blocks.
constexpr Decomp kDecomp[] = {
    {0x0929, 0x0928, 0x093C}, {0x0931, 0x0930, 0x093C}, {0x0934, 0x0933, 0x093C},
    {0x0958, 0x0915, 0x093C}, {0x0959, 0x0916, 0x093C}, {0x095A, 0x0917, 0x093C},
    {0x095B, 0x091C, 0x093C}, {0x095C, 0x0921, 0x093C}, {0x095D, 0x0922, 0x093C},
    {0x095E, 0x092B, 0x093C}, {0x095F, 0x092F, 0x093C},
    {0x09CB, 0x09C7, 0x09BE}, {0x09CC, 0x09C7, 0x09D7},
    {0x09DC, 0x09A1, 0x09BC}, {0x09DD, 0x09A2, 0x09BC}, {0x09DF, 0x09AF, 0x09BC},
    {0x0B94, 0x0B92, 0x0BD7}, {0x0BCA, 0x0BC6, 0x0BBE}, {0x0BCB, 0x0BC7, 0x0BBE},
    {0x0BCC, 0x0BC6, 0x0BD7},
};
// Pairs that NFC composes again (the others above are composition exclusions).
constexpr Decomp kCompose[] = {
    {0x0929, 0x0928, 0x093C}, {0x0931, 0x0930, 0x093C}, {0x0934, 0x0933, 0x093C},
    {0x09CB, 0x09C7, 0x09BE}, {0x09CC, 0x09C7, 0x09D7},
    {0x0B94, 0x0B92, 0x0BD7}, {0x0BCA, 0x0BC6, 0x0BBE}, {0x0BCB, 0x0BC7, 0x0BBE},
    {0x0BCC, 0x0BC6, 0x0BD7},
};

std::u16string Nfc(std::u16string_view in) {
    std::u16string d;
    d.reserve(in.size() + 8);
    for (char16_t c : in) {
        bool done = false;
        for (const Decomp& x : kDecomp) {
            if (x.c == c) {
                d.push_back(x.a);
                d.push_back(x.b);
                done = true;
                break;
            }
        }
        if (!done) d.push_back(c);
    }
    // canonical order: a stable sort of each run of combining marks by class
    for (std::size_t i = 1; i < d.size(); ++i) {
        for (std::size_t j = i; j > 0; --j) {
            const int a = CombiningClass(d[j - 1]), b = CombiningClass(d[j]);
            if (a == 0 || b == 0 || a <= b) break;
            std::swap(d[j - 1], d[j]);
        }
    }
    std::u16string out;
    out.reserve(d.size());
    for (char16_t c : d) {
        if (!out.empty()) {
            bool composed = false;
            for (const Decomp& x : kCompose) {
                if (x.a == out.back() && x.b == c) {
                    out.back() = x.c;
                    composed = true;
                    break;
                }
            }
            if (composed) continue;
        }
        out.push_back(c);
    }
    return out;
}

// ---- Kruti Dev 010 ------------------------------------------------------------------

constexpr char16_t kVirama = 0x094D, kNukta = 0x093C, kAnusvara = 0x0902, kShortI = 0x093F;
constexpr char16_t kIMark = u'f', kRephMark = u'Z';

bool IsDevaConsonant(char16_t c) {
    return (c >= 0x0915 && c <= 0x0939) || (c >= 0x0958 && c <= 0x095F) || (c >= 0x0978 && c <= 0x097F);
}
bool IsDevaMark(char16_t c) {
    return (c >= 0x0900 && c <= 0x0903) || c == 0x093A || c == 0x093B || (c >= 0x093E && c <= 0x094C) ||
           c == 0x094E || c == 0x094F || (c >= 0x0955 && c <= 0x0957) || c == 0x0962 || c == 0x0963;
}
// Length of a consonant (+ nukta) at i, or 0.
std::size_t ConsonantAt(const std::u16string& t, std::size_t i) {
    if (i >= t.size() || !IsDevaConsonant(t[i])) return 0;
    return (i + 1 < t.size() && t[i + 1] == kNukta) ? 2 : 1;
}
// End of the longest cluster C(+nukta) (virama C(+nukta))* that starts at i, or i.
std::size_t ClusterEnd(const std::u16string& t, std::size_t i) {
    std::size_t n = ConsonantAt(t, i);
    if (!n) return i;
    std::size_t end = i + n;
    while (end < t.size() && t[end] == kVirama) {
        const std::size_t m = ConsonantAt(t, end + 1);
        if (!m) break;
        end += 1 + m;
    }
    return end;
}

}  // namespace

std::u16string KrutiDevToUnicode(std::u16string_view input) {
    std::u16string text = NormalizeLegacyInput(input);
    // 1. ordered glyph table
    for (std::size_t i = 0; i < Count(kKrutiDev); ++i) ReplaceAll(text, kKrutiDev[i].from, kKrutiDev[i].to);
    // 2. glyphs that combine the short-i sign or the reph with other marks
    ReplaceAll(text, u"±", u"Zं");
    ReplaceAll(text, u"Æ", u"र्f");
    ReplaceAll(text, u"É", u"र्fं");
    ReplaceAll(text, u"Ç", u"fं");
    ReplaceAll(text, u"¯", u"fं");
    // 3. the short-i sign is typed before the whole cluster; Unicode puts it after
    {
        std::u16string out;
        out.reserve(text.size());
        std::size_t i = 0;
        while (i < text.size()) {
            if (text[i] == kIMark) {
                std::size_t j = i + 1;
                const bool anusvara = j < text.size() && text[j] == kAnusvara;
                if (anusvara) ++j;
                const std::size_t end = ClusterEnd(text, j);
                if (end > j) {
                    out.append(text, j, end - j);
                    out.push_back(kShortI);
                    if (anusvara) out.push_back(kAnusvara);
                    i = end;
                    continue;
                }
            }
            out.push_back(text[i]);
            ++i;
        }
        text.swap(out);
    }
    ReplaceAll(text, u"f", u"ि");
    // 4. long i + reph
    ReplaceAll(text, u"Ê", u"ीZ");
    // 5. the reph is typed after the syllable; Unicode puts ra + virama before it
    ReplaceAll(text, u"्Z", u"Z");
    {
        std::u16string out;
        out.reserve(text.size() + 8);
        std::size_t i = 0;
        while (i < text.size()) {
            const std::size_t end = ClusterEnd(text, i);
            if (end > i) {
                std::size_t m = end;
                while (m < text.size() && IsDevaMark(text[m])) ++m;
                if (m < text.size() && text[m] == kRephMark) {
                    out += u"र्";
                    out.append(text, i, m - i);
                    i = m + 1;
                    continue;
                }
            }
            out.push_back(text[i]);
            ++i;
        }
        text.swap(out);
    }
    ReplaceAll(text, u"Z", u"र्");
    // 6. clean-ups
    ReplaceAll(text, u"्ा", u"");
    ReplaceAll(text, u"ंं", u"ं");
    {
        // a nukta typed after the ra-phala belongs to the consonant before it
        std::u16string out;
        out.reserve(text.size() + 4);
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (IsDevaConsonant(text[i]) && i + 2 < text.size() && text[i + 1] == kVirama && text[i + 2] == 0x0931) {
                out.push_back(text[i]);
                out += u"़्र";
                i += 2;
                continue;
            }
            out.push_back(text[i]);
        }
        text.swap(out);
    }
    // "%" is a visarga after a Devanagari letter and a plain colon anywhere else
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] != 0x0903) continue;
        const char16_t p = i ? text[i - 1] : 0;
        const bool deva = (p >= 0x0900 && p <= 0x094F) || (p >= 0x0955 && p <= 0x0963);
        if (!deva) text[i] = u':';
    }
    std::u16string clean;
    clean.reserve(text.size());
    for (char16_t c : text)
        if (c != 0x200B && c != 0xFEFF) clean.push_back(c);
    return Nfc(clean);
}

// ---- Bamini ---------------------------------------------------------------------------

namespace {

using GlyphMap = std::map<char16_t, std::u16string>;

template <std::size_t N>
GlyphMap MakeMap(const LegacyPair (&t)[N]) {
    GlyphMap m;
    for (const LegacyPair& p : t) m[p.from[0]] = p.to;
    return m;
}

struct BaminiBase {
    std::u16string text;
    bool bare = false;
    std::size_t end = 0;
};

const GlyphMap& BaminiConsonants() { static const GlyphMap m = MakeMap(kBaminiConsonant); return m; }
const GlyphMap& BaminiLigatures() { static const GlyphMap m = MakeMap(kBaminiLigature); return m; }
const GlyphMap& BaminiPostSigns() { static const GlyphMap m = MakeMap(kBaminiPostSign); return m; }
const GlyphMap& BaminiPreSigns() { static const GlyphMap m = MakeMap(kBaminiPreSign); return m; }
const GlyphMap& BaminiOther() { static const GlyphMap m = MakeMap(kBaminiOther); return m; }

char16_t At(const std::u16string& s, std::size_t i) { return i < s.size() ? s[i] : 0; }

bool ReadBaminiBase(const std::u16string& s, std::size_t i, BaminiBase& b) {
    const char16_t c = At(s, i);
    if (!c) return false;
    if (c == u'f' && At(s, i + 1) == u';' && At(s, i + 2) == u'\\') {  // க்ஷ
        b = {u"க்ஷ", true, i + 3};
        return true;
    }
    const char16_t n = At(s, i + 1);
    if (c == u'h' && (n == u'p' || n == u'P' || n == u';')) {  // old-style ர (hp = ரி)
        b = {u"ர", true, i + 1};
        return true;
    }
    auto it = BaminiConsonants().find(c);
    if (it != BaminiConsonants().end()) {
        b = {it->second, true, i + 1};
        return true;
    }
    it = BaminiLigatures().find(c);
    if (it != BaminiLigatures().end()) {
        b = {it->second, false, i + 1};
        return true;
    }
    return false;
}

}  // namespace

std::u16string BaminiToUnicode(std::u16string_view input) {
    const std::u16string s = NormalizeLegacyInput(input);
    const GlyphMap& post = BaminiPostSigns();
    const GlyphMap& pre = BaminiPreSigns();
    const GlyphMap& other = BaminiOther();
    std::u16string out;
    out.reserve(s.size());
    std::size_t i = 0;
    while (i < s.size()) {
        const char16_t c = s[i];
        auto p = pre.find(c);
        if (p != pre.end()) {  // ெ ே ை typed before the consonant; ொ ோ ௌ around it
            BaminiBase base;
            if (ReadBaminiBase(s, i + 1, base) && base.bare) {
                std::size_t k = base.end;
                std::u16string sign = p->second;
                if (c == u'n' && At(s, k) == u'h') {
                    sign = u"ொ";
                    ++k;
                } else if (c == u'N' && At(s, k) == u'h') {
                    sign = u"ோ";
                    ++k;
                } else if (c == u'n' && At(s, k) == u's' && !post.count(At(s, k + 1))) {
                    sign = u"ௌ";
                    ++k;
                }
                out += base.text + sign;
                i = k;
                continue;
            }
            out += p->second;
            ++i;
            continue;
        }
        if (c == u'x' && At(s, i + 1) == u's') {  // ஔ
            out += u"ஔ";
            i += 2;
            continue;
        }
        BaminiBase base;
        if (ReadBaminiBase(s, i, base)) {
            std::size_t k = base.end;
            std::u16string text = base.text;
            const char16_t next = At(s, k);
            if (base.bare) {
                const char16_t after = At(s, k + 1);
                const bool rIsNext = next == u'h' && (after == u'p' || after == u'P' || after == u';');
                auto ps = next ? post.find(next) : post.end();
                if (ps != post.end() && !rIsNext) {
                    text += ps->second;
                    ++k;
                } else if (text == u"ஞ" && next == u'c') {  // ஞு / ஞூ
                    const bool uu = after == u'}';
                    text += uu ? u"ூ" : u"ு";
                    k += uu ? 2 : 1;
                }
            } else if (!text.empty() && text.back() == 0x0BC1 && (next == u'h' || next == u'}' || next == u'+')) {
                text.back() = 0x0BC2;  // u ligature + hook = uu
                ++k;
            }
            out += text;
            i = k;
            continue;
        }
        if (c == u'h') out += u"ா";
        else if (c == u'p') out += u"ி";
        else if (c == u'P') out += u"ீ";
        else {
            auto o = other.find(c);
            if (o != other.end()) out += o->second;
            else out.push_back(c);
        }
        ++i;
    }
    return Nfc(out);
}

// ---- Bijoy (SutonnyMJ) ----------------------------------------------------------------

namespace {

constexpr char16_t kHasanta = 0x09CD, kZwnj = 0x200C, kReph = 0xE000, kChandra = 0x0981;

bool IsBengaliConsonant(char16_t c) {
    return (c >= 0x0995 && c <= 0x09B9 && c != 0x09A9 && c != 0x09B1 && c != 0x09B3 && c != 0x09B4 &&
            c != 0x09B5) ||
           c == 0x09DC || c == 0x09DD || c == 0x09DF;
}
bool IsPreKar(char16_t c) { return c == 0x09BF || c == 0x09C7 || c == 0x09C8; }
bool IsPostKar(char16_t c) {
    return c == 0x09BE || c == 0x09C0 || c == 0x09C1 || c == 0x09C2 || c == 0x09C3 || c == 0x09D7 ||
           c == 0x09CB || c == 0x09CC;
}
bool IsSign(char16_t c) { return c == 0x0981 || c == 0x0982 || c == 0x0983; }

struct Cluster {
    std::u16string text, kars, signs;
    bool reph = false;
    std::size_t end = 0;
};

Cluster ReadCluster(const std::u16string& a, std::size_t start) {
    Cluster cl;
    cl.text.push_back(a[start]);
    std::size_t k = start + 1;
    auto absorb = [&]() {
        for (;;) {
            if (At(a, k) == kHasanta && IsBengaliConsonant(At(a, k + 1))) {
                cl.text.push_back(kHasanta);
                cl.text.push_back(a[k + 1]);
                k += 2;
            } else if (At(a, k) == kZwnj && At(a, k + 1) == kHasanta && At(a, k + 2) == 0x09AF &&
                       cl.text.back() == 0x09B0) {
                cl.text += u"‌্য";  // র‌্য
                k += 3;
            } else {
                return;
            }
        }
    };
    absorb();
    for (;;) {
        const char16_t c = At(a, k);
        if (c == kReph && !cl.reph) {
            cl.reph = true;
            ++k;
        } else if (c && IsPostKar(c)) {
            cl.kars.push_back(c);
            ++k;
        } else if (c && IsSign(c)) {
            cl.signs.push_back(c);
            ++k;
        } else if (c == kHasanta && IsBengaliConsonant(At(a, k + 1)) &&
                   (!cl.kars.empty() || !cl.signs.empty() || cl.reph)) {
            absorb();  // a phala typed after the vowel sign still belongs to the cluster
        } else {
            break;
        }
    }
    cl.end = k;
    return cl;
}

void EmitCluster(std::u16string& out, const Cluster& cl, char16_t preKar, const std::u16string& deferred) {
    std::u16string kars = cl.kars;
    std::u16string vowel;
    if (preKar == 0x09C7 && !kars.empty() && kars[0] == 0x09BE) {
        vowel = u"ো";
        kars.erase(0, 1);
    } else if (preKar == 0x09C7 && kars.find(0x09D7) != std::u16string::npos) {
        vowel = u"ৌ";
        kars.erase(kars.find(0x09D7), 1);
    } else if (preKar) {
        vowel.push_back(preKar);
    }
    if (cl.reph) out += u"র্";
    out += cl.text + vowel + kars + deferred + cl.signs;
}

}  // namespace

std::u16string BijoyToUnicode(std::u16string_view input) {
    const std::u16string s = NormalizeLegacyInput(input);
    static const std::map<std::u16string, std::u16string> table = [] {
        std::map<std::u16string, std::u16string> m;
        for (const LegacyPair& p : kBijoy) m[p.from] = p.to;
        return m;
    }();
    // glyphs to Unicode, longest key first, still in visual order
    std::u16string mapped;
    mapped.reserve(s.size() + 8);
    for (std::size_t i = 0; i < s.size();) {
        bool matched = false;
        for (std::size_t len = 2; len >= 1 && !matched; --len) {
            if (i + len > s.size()) continue;
            auto it = table.find(s.substr(i, len));
            if (it != table.end()) {
                mapped += it->second;
                i += len;
                matched = true;
            }
        }
        if (!matched) mapped.push_back(s[i++]);
    }
    std::u16string a;
    a.reserve(mapped.size());
    for (char16_t c : mapped)
        if (!(c == kHasanta && !a.empty() && a.back() == kHasanta)) a.push_back(c);

    std::u16string out;
    out.reserve(a.size() + 8);
    std::size_t i = 0;
    while (i < a.size()) {
        const char16_t c = a[i];
        if (IsPreKar(c)) {  // ি ে ৈ are typed before the consonant; ঁ may sit between them
            std::size_t j = i + 1;
            std::u16string deferred;
            while (At(a, j) == kChandra) deferred.push_back(a[j++]);
            if (IsBengaliConsonant(At(a, j))) {
                const Cluster cl = ReadCluster(a, j);
                EmitCluster(out, cl, c, deferred);
                i = cl.end;
                continue;
            }
            out.push_back(c);
            ++i;
            continue;
        }
        if (IsBengaliConsonant(c)) {
            const Cluster cl = ReadCluster(a, i);
            EmitCluster(out, cl, 0, u"");
            i = cl.end;
            continue;
        }
        if (c == kReph) out += u"র্";
        else out.push_back(c);
        ++i;
    }
    ReplaceAll(out, u"অা", u"আ");
    return Nfc(out);
}

}  // namespace sulekhani::editor
