// Engine unit tests (Step 2). Build and run: build.cmd test
#include <cstdio>
#include <string>

#include <algorithm>

#include "../generated/tables_bn.h"
#include "../generated/tables_gu.h"
#include "../generated/tables_hi.h"
#include "../generated/tables_kn.h"
#include "../generated/tables_ml.h"
#include "../generated/tables_or.h"
#include "../generated/tables_pa.h"
#include "../generated/tables_sa.h"
#include "../generated/tables_ta.h"
#include "../generated/tables_te.h"
#include "../src/engine/engine.h"

using namespace sulekhani;

namespace {

int g_fail = 0, g_pass = 0;

// Simulates the text service: a document, plus the "armed" state that says the
// text before the caret was written by us and the caret has not moved since.
struct Doc {
    explicit Doc(const LayoutDef& l) : eng(l) {}
    Engine eng;
    std::u16string text;
    bool armed = false;

    void Key(unsigned sc, unsigned shift = 0, bool caps = false, unsigned vk = 0,
             bool ext = false) {
        KeyInput k;
        k.sc = sc;
        k.shift = shift;
        k.capsLock = caps;
        k.vk = vk;
        k.extended = ext;
        std::u16string_view before;
        if (armed) before = std::u16string_view(text).substr(text.size() >= 2 ? text.size() - 2 : 0);
        KeyResult r = eng.OnKey(k, before);
        if (r.handled) {
            text.erase(text.size() - std::min<size_t>(r.deleteBefore, text.size()));
            text += r.text;
            armed = true;
        } else {
            if (sc == 0x39 && !(shift & (kCtrl | kAlt))) text += u" ";  // the app types the Space
            Other();
        }
    }
    void Other() {  // unhandled key / click / focus change (R3.3)
        armed = false;
        eng.Reset();
    }
};

std::string Hex(const std::u16string& s) {
    std::string out;
    char b[8];
    for (char16_t c : s) {
        std::snprintf(b, sizeof b, "%04X ", unsigned(c));
        out += b;
    }
    return out;
}

void Expect(const char* name, const std::u16string& got, const std::u16string& want) {
    if (got == want) {
        ++g_pass;
    } else {
        ++g_fail;
        std::printf("FAIL %s\n  got:  %s\n  want: %s\n", name, Hex(got).c_str(), Hex(want).c_str());
    }
}

void ExpectBool(const char* name, bool got, bool want) {
    if (got == want) ++g_pass;
    else { ++g_fail; std::printf("FAIL %s: got %d want %d\n", name, got, want); }
}

// scan codes
constexpr unsigned A = 0x1E, E = 0x12, I = 0x17, O = 0x18, U = 0x16, K = 0x25, V = 0x2F,
                   Y = 0x15, Q = 0x10, F = 0x21, J = 0x24, C = 0x2E, SPACE = 0x39,
                   GRAVE = 0x29, COMMA = 0x33, X = 0x2D, DEL = 0x53;
constexpr unsigned SH = kShift, CTRL = kCtrl, ALTGR = kCtrl | kAlt;

void Kannada() {
    const LayoutDef& L = t_kn::kLayout;
    { Doc d(L); d.Key(K); d.Key(E); Expect("kn KA E", d.text, u"ಕೆ"); }
    { Doc d(L); d.Key(K); d.Key(SPACE); d.Key(E); Expect("kn KA space E", d.text, u"ಕ ಎ"); }
    { Doc d(L); d.Key(E); Expect("kn E alone", d.text, u"ಎ"); }
    { Doc d(L); d.Key(K); d.Other(); d.Key(E); Expect("kn KA click E", d.text, u"ಕಎ"); }
    { Doc d(L); d.Key(K); d.Key(K); d.Key(E); Expect("kn KA KA E", d.text, u"ಕಕೆ"); }
    { Doc d(L); d.Key(K); d.Key(E); d.Key(E); Expect("kn KE E", d.text, u"ಕೆಎ"); }
    { Doc d(L); d.Key(K); d.Key(A); Expect("kn KA a = inherent", d.text, u"ಕ"); }
    { Doc d(L); d.Key(K); d.Key(A); d.Key(I); Expect("kn K a i", d.text, u"ಕಇ"); }
    { Doc d(L); d.Key(K); d.Key(A, SH); Expect("kn K A", d.text, u"ಕಾ"); }
    { Doc d(L); d.Key(A, SH); Expect("kn A alone", d.text, u"ಆ"); }
    // D4 table, every vowel key, after a consonant and alone
    struct { unsigned sc, sh; const char16_t* alone; const char16_t* matra; } t[] = {
        {I, 0, u"ಇ", u"ಿ"}, {I, SH, u"ಈ", u"ೀ"},
        {U, 0, u"ಉ", u"ು"}, {U, SH, u"ಊ", u"ೂ"},
        {E, 0, u"ಎ", u"ೆ"}, {E, SH, u"ಏ", u"ೇ"},
        {O, 0, u"ಒ", u"ೊ"}, {O, SH, u"ಓ", u"ೋ"},
        {V, SH, u"ಔ", u"ೌ"}, {Y, SH, u"ಐ", u"ೈ"},
    };
    for (auto& v : t) {
        Doc a(L); a.Key(v.sc, v.sh); Expect("kn D4 alone", a.text, v.alone);
        Doc m(L); m.Key(K); m.Key(v.sc, v.sh);
        Expect("kn D4 matra", m.text, std::u16string(u"ಕ") + v.matra);
    }
    { Doc d(L); d.Key(V); d.Key(Y); Expect("kn v y consonants", d.text, u"ವಯ"); }
    // D5 avagraha
    { Doc d(L); d.Key(E); d.Key(A); Expect("kn E a", d.text, u"ಎಽ"); }
    { Doc d(L); d.Key(K); d.Key(E); d.Key(A); Expect("kn KE a", d.text, u"ಕೆಽ"); }
    { Doc d(L); d.Key(E, SH); d.Key(A); Expect("kn EE a", d.text, u"ಏಽ"); }
    { Doc d(L); d.Key(K); d.Key(O, SH); d.Key(A); Expect("kn KOO a", d.text, u"ಕೋಽ"); }
    { Doc d(L); d.Key(K); d.Key(I); d.Key(A); Expect("kn KI a = standalone", d.text, u"ಕಿಅ"); }
    { Doc d(L); d.Key(E); d.Other(); d.Key(A); Expect("kn E click a", d.text, u"ಎಅ"); }
    // R3.5 ligatures keep working and take matras
    { Doc d(L); d.Key(K, 0, true); d.Key(E); Expect("kn Caps k = ksha, E (D28)", d.text, u"ಕ್ಷೆ"); }
    { Doc d(L); d.Key(J, 0, true); Expect("kn Caps j = jnya (D28)", d.text, u"ಜ್ಞ"); }
    { Doc d(L); d.Key(0x1F, 0, true); d.Key(I); Expect("kn Caps s = shrii, I (D28)", d.text, u"ಶ್ರೀಇ"); }
    // virama ends the consonant: next vowel is standalone
    { Doc d(L); d.Key(K); d.Key(F); d.Key(E); Expect("kn K virama E", d.text, u"ಕ್ಎ"); }
    // keys that are not ours
    ExpectBool("kn Ctrl+C", Doc(L).eng.WouldHandle({C, false, 'C', CTRL, false}), false);
    ExpectBool("kn Alt+K", Doc(L).eng.WouldHandle({K, false, 'K', kAlt, false}), false);
    ExpectBool("kn Delete", Doc(L).eng.WouldHandle({DEL, true, 0x2E, 0, false}), false);
    ExpectBool("kn NumDel", Doc(L).eng.WouldHandle({DEL, false, 0x2E, 0, false}), false);
    { Doc d(L); d.Key(DEL, 0, false, 0x6E); Expect("kn Num .", d.text, u"."); }
    // ` key: KLC cell is %%, the LIGATURE row gives ZWJ + virama
    { Doc d(L); d.Key(GRAVE); d.Key(GRAVE, SH); Expect("kn ` Shift+` = curly quotes (D33)", d.text, u"‘“"); }
    { Doc d(L); d.Key(GRAVE, 0, true); d.Key(GRAVE, SH, true); Expect("kn Caps ` ~ (D33)", d.text, u"`~"); }
    { Doc d(L); d.Key(K); d.Key(F, SH); d.Key(E); Expect("kn k Shift+F e = visible halant, then e", d.text, u"\u0C95\u0CCD\u200C\u0C8E"); }
    // SGCap / Caps Lock row
    { Doc d(L); d.Key(0x03, SH, true); Expect("kn caps Shift+2", d.text, u"@"); }
    // D6: old standalone-vowel keys are punctuation again (also with Caps Lock)
    struct { unsigned sc, sh; bool caps; const char16_t* want; } p[] = {
        {0x27, 0, false, u";"}, {0x27, SH, false, u":"}, {0x27, 0, true, u";"},
        {0x28, 0, false, u"’"}, {0x28, SH, false, u"”"},             // D33 curly quotes
        {0x28, 0, true, u"'"}, {0x28, SH, true, u"\""},              // ASCII on Caps Lock
        {0x1A, 0, false, u"["}, {0x1A, SH, false, u"{"},
        {0x1B, 0, false, u"]"}, {0x1B, SH, false, u"}"},
        {COMMA, 0, false, u","}, {COMMA, SH, false, u"<"},
        {0x34, 0, false, u"."}, {0x34, SH, false, u">"},
    };
    for (auto& x : p) { Doc d(L); d.Key(x.sc, x.sh, x.caps); Expect("kn D6 punctuation", d.text, x.want); }
    { Doc d(L); d.Key(K); d.Key(0x27); d.Key(I); Expect("kn K ; i", d.text, u"ಕ;ಇ"); }
    // D7: Space is passed to the application
    ExpectBool("kn Space passes through", Doc(L).eng.WouldHandle({SPACE, false, 0x20, 0, false}), false);
    ExpectBool("kn Shift+Space passes through", Doc(L).eng.WouldHandle({SPACE, false, 0x20, SH, false}), false);
    // D8: freed keys carry missing Kannada characters
    // D20: Shift+X = KaGaPa's special key
    { Doc d(L); d.Key(J); d.Key(X, SH); d.Key(A, SH); Expect("kn ja Shift+X A = zaa (D20)", d.text, u"\u0C9C\u0CBC\u0CBE"); }
    { Doc d(L); d.Key(K); d.Key(0x13, SH); d.Key(X, SH); Expect("kn k R Shift+X = kRR (D20)", d.text, u"\u0C95\u0CC4"); }
    { Doc d(L); d.Key(X, SH); Expect("kn Shift+X alone writes nothing (D20)", d.text, u""); }
    { Doc d(L); d.Key(0x2C, 0, true); Expect("kn Caps z = vocalic L (D28)", d.text, u"\u0C8C"); }
    { Doc d(L); d.Key(K); d.Key(0x2C, 0, true); Expect("kn k Caps z = sign L (D28)", d.text, u"\u0C95\u0CE2"); }
    { Doc d(L); d.Key(0x2C, SH); Expect("kn Shift+Z = nga (D17)", d.text, u"\u0C99"); }
    { Doc d(L); d.Key(0x35); Expect("kn / is punctuation (D17)", d.text, u"/"); }

    { Doc d(L); d.Key(0x07, SH); d.Key(0x08, SH); Expect("kn Shift+6 Shift+7 = ^ & (KaGaPa)", d.text, u"^&"); }
    { Doc d(L); d.Key(0x2C); d.Key(I); Expect("kn Z = nya + matra", d.text, u"ಞಿ"); }
    // D10: Shift+R is a vowel key (standalone or matra)
    { Doc d(L); d.Key(0x13, SH); Expect("kn Shift+R alone", d.text, u"ಋ"); }
    { Doc d(L); d.Key(K); d.Key(0x13, SH); Expect("kn K Shift+R", d.text, u"ಕೃ"); }
    { Doc d(L); d.Key(F, 0, true); Expect("kn Caps f = vocalic RR (D28)", d.text, u"\u0CE0"); }
    { Doc d(L); d.Key(K); d.Key(F, 0, true); Expect("kn k Caps f = RR sign (D28)", d.text, u"\u0C95\u0CC4"); }
    { Doc d(L); d.Key(X, 0, true); d.Key(K); d.Key(X, 0, true); Expect("kn Caps x LL alone / after ka (D28)", d.text, u"\u0CE1\u0C95\u0CE3"); }
    { Doc d(L); d.Key(K); d.Key(0x13, SH); d.Key(0x13, SH); Expect("kn K R R", d.text, u"ಕೃಋ"); }
    { Doc d(L); d.Key(0x13, 0, true); d.Key(I); Expect("kn Caps r = RRA + matra (D28)", d.text, u"ಱಿ"); }
    { Doc d(L); d.Key(0x26, 0, true); d.Key(U); Expect("kn Caps l = LLLA + matra (D28)", d.text, u"ೞು"); }
    { Doc d(L); d.Key(0x34, 0, true); d.Key(0x34, SH, true); Expect("kn Caps . dandas (D28)", d.text, u"।॥"); }
    { Doc d(L); d.Key(0x32, 0, true); Expect("kn Caps m candrabindu (D28)", d.text, u"ಁ"); }
    ExpectBool("kn AltGr+; free", Doc(L).eng.WouldHandle({0x27, false, 0xBA, ALTGR, false}), false);
}

void Sanskrit() {
    const LayoutDef& L = t_sa::kLayout;
    { Doc d(L); d.Key(K); d.Key(E); Expect("sa KA E", d.text, u"के"); }
    { Doc d(L); d.Key(E); Expect("sa E alone", d.text, u"ए"); }
    // D9: Shift+E / Shift+O = short e / short o
    { Doc d(L); d.Key(K); d.Key(E, SH); Expect("sa K Shift+E", d.text, u"कॆ"); }
    { Doc d(L); d.Key(E, SH); Expect("sa Shift+E alone", d.text, u"ऎ"); }
    { Doc d(L); d.Key(O, SH); Expect("sa Shift+O alone", d.text, u"ऒ"); }
    { Doc d(L); d.Key(K); d.Key(O, SH); Expect("sa K Shift+O", d.text, u"कॊ"); }
    { Doc d(L); d.Key(Y, SH); Expect("sa Shift+Y alone", d.text, u"ऐ"); }
    { Doc d(L); d.Key(K); d.Key(Y, SH); Expect("sa K Shift+Y", d.text, u"कै"); }
    { Doc d(L); d.Key(V, SH); Expect("sa Shift+V alone", d.text, u"औ"); }
    { Doc d(L); d.Key(K); d.Key(V, SH); Expect("sa K Shift+V", d.text, u"कौ"); }
    { Doc d(L); d.Key(Y); d.Key(V); Expect("sa y v consonants", d.text, u"यव"); }
    { Doc d(L); d.Key(0x27); d.Key(0x27, SH); d.Key(0x28); d.Key(COMMA, SH);
      Expect("sa D6 punctuation (' = curly quote, D31)", d.text, u";:’<"); }
    { Doc d(L); d.Key(0x34); Expect("sa danda kept", d.text, u"।"); }
    ExpectBool("sa Space passes through", Doc(L).eng.WouldHandle({SPACE, false, 0x20, 0, false}), false);
    { Doc d(L); d.Key(K); d.Key(SPACE); d.Key(E); Expect("sa KA space E", d.text, u"क ए"); }
    { Doc d(L); d.Key(K); d.Other(); d.Key(E); Expect("sa KA click E", d.text, u"कए"); }
    { Doc d(L); d.Key(K); d.Key(K); d.Key(E); Expect("sa KA KA E", d.text, u"कके"); }
    { Doc d(L); d.Key(K); d.Key(A); d.Key(U); Expect("sa K a u", d.text, u"कउ"); }
    // D2 avagraha
    { Doc d(L); d.Key(E); d.Key(A); Expect("sa E a", d.text, u"एऽ"); }
    { Doc d(L); d.Key(O); d.Key(A); Expect("sa O a", d.text, u"ओऽ"); }
    { Doc d(L); d.Key(A, SH); d.Key(A); Expect("sa AA a (D33)", d.text, u"आऽ"); }
    { Doc d(L); d.Key(K); d.Key(A, SH); d.Key(A); Expect("sa KAA a (D33)", d.text, u"काऽ"); }
    { Doc d(L); d.Key(Q, SH); d.Key(E); d.Key(A); Expect("sa THE a", d.text, u"ठेऽ"); }
    { Doc d(L); d.Key(K); d.Key(E, SH); d.Key(A); Expect("sa K short-e a = standalone", d.text, u"कॆअ"); }
    { Doc d(L); d.Key(K); d.Key(Y, SH); d.Key(A); Expect("sa KAI a = standalone", d.text, u"कैअ"); }
    // ligatures on Ctrl layers (KLC LIGATURE section)
    { Doc d(L); d.Key(J, SH, true); d.Key(I); Expect("sa Caps Shift+j = jnya, I (D28)", d.text, u"ज्ञि"); }
    { Doc d(L); d.Key(0x31, 0, true); d.Key(A, SH); Expect("sa Caps n = ksha, A (D28)", d.text, u"क्षा"); }
    // nukta (Shift+X, D31) keeps the consonant
    { Doc d(L); d.Key(K); d.Key(X, SH); d.Key(A, SH); Expect("sa K nukta A (D31)", d.text, u"क़ा"); }
    // same changes as Kannada
    { Doc d(L); d.Key(0x2C); d.Key(I); Expect("sa Z = nya + matra", d.text, u"ञि"); }
    { Doc d(L); d.Key(GRAVE, 0, true); Expect("sa Caps ` = virama ZWNJ (D31)", d.text, u"्‌"); }
    { Doc d(L); d.Key(GRAVE); d.Key(GRAVE, SH); Expect("sa ` Shift+` = curly quotes (D31)", d.text, u"‘“"); }
    { Doc d(L); d.Key(0x2B); Expect("sa \\ = om (D31)", d.text, u"ॐ"); }
    { Doc d(L); d.Key(0x34); d.Key(0x34); Expect("sa . . = double danda (D32)", d.text, u"॥"); }
    { Doc d(L); d.Key(K); d.Key(0x34); d.Key(0x34); d.Key(0x34); Expect("sa k . . . (D32)", d.text, u"क॥।"); }
    { Doc d(L); d.Key(0x34, SH); Expect("sa Shift+. = > (D32)", d.text, u">"); }
    { Doc d(L); d.Key(0x34); d.Key(0x34, 0, true); Expect("sa . Caps . = danda full stop (D32)", d.text, u"।."); }
    { Doc d(L); d.Key(0x35, SH, true); Expect("sa Caps Shift+/ = backslash (D31)", d.text, u"\\"); }
    // D10: Shift+R / Shift+F / Shift+Z (D31, was Shift+X) are vowel keys (standalone or matra)
    { Doc d(L); d.Key(0x13, SH); Expect("sa Shift+R alone", d.text, u"ऋ"); }
    { Doc d(L); d.Key(K); d.Key(0x13, SH); Expect("sa K Shift+R", d.text, u"कृ"); }
    { Doc d(L); d.Key(F, SH); Expect("sa Shift+F alone", d.text, u"ॠ"); }
    { Doc d(L); d.Key(K); d.Key(F, SH); Expect("sa K Shift+F", d.text, u"कॄ"); }
    { Doc d(L); d.Key(0x2C, SH); Expect("sa Shift+Z alone (D31)", d.text, u"ऌ"); }
    { Doc d(L); d.Key(K); d.Key(0x2C, SH); Expect("sa K Shift+Z (D31)", d.text, u"कॢ"); }
    { Doc d(L); d.Key(F, SH, true); d.Key(K); d.Key(F, SH, true); Expect("sa Caps Shift+f LL alone / after ka (D28)", d.text, u"ॡकॣ"); }
    { Doc d(L); d.Key(0x13, 0, true); d.Key(I); Expect("sa Caps r = RRA + matra", d.text, u"ऱि"); }
    ExpectBool("sa Shift+AltGr+R free", Doc(L).eng.WouldHandle({0x13, false, 'R', ALTGR | SH, false}), false);
    { Doc d(L); d.Key(0x26, 0, true); Expect("sa Caps l = LLLA", d.text, u"ऴ"); }
    { Doc d(L); d.Key(0x1A); d.Key(0x1A, SH); d.Key(0x1B); d.Key(0x1B, SH); Expect("sa brackets", d.text, u"[{]}"); }
    { Doc d(L); d.Key(0x23, SH, true); Expect("sa Caps Shift+h = jihvamuliya (D28)", d.text, u"ᳵ"); }
    // Caps Lock SGCap row is unchanged KLC
    { Doc d(L); d.Key(A, 0, true); Expect("sa caps a", d.text, u"ऄ"); }
    // AltGr layer
    { Doc d(L); d.Key(0x31, SH, true); Expect("sa Caps Shift+n = nnna (D28)", d.text, u"ऩ"); }
    ExpectBool("sa Ctrl+C", Doc(L).eng.WouldHandle({C, false, 'C', CTRL, false}), false);
    ExpectBool("sa Ctrl+V", Doc(L).eng.WouldHandle({V, false, 'V', CTRL, false}), false);
}

// chart languages (input/layouts/*.tsv, D14)
void Charts() {
    constexpr unsigned XK = X, R_ = 0x13, N_ = 0x31, L_ = 0x26, T_ = 0x14, M_ = 0x32;
    {  // Devanagari (Hindi, Marathi, Konkani share the chart)
        const LayoutDef& L = t_hi::kLayout;
        { Doc d(L); d.Key(K); d.Key(E); Expect("hi ke", d.text, u"के"); }
        { Doc d(L); d.Key(E); Expect("hi e alone", d.text, u"ए"); }
        { Doc d(L); d.Key(K); d.Key(E, SH); Expect("hi k E = candra e sign", d.text, u"कॅ"); }
        // D27: Caps Lock layer (no AltGr)
        { Doc d(L); d.Key(K); d.Key(COMMA, SH); d.Key(0x34, SH); Expect("hi Shift+, Shift+. = < > (D27)", d.text, u"क<>"); }
        { Doc d(L); d.Key(E, 0, true); Expect("hi Caps e alone = short e (D27)", d.text, u"ऎ"); }
        { Doc d(L); d.Key(K); d.Key(E, 0, true); Expect("hi k Caps e = short e sign (D27)", d.text, u"कॆ"); }
        { Doc d(L); d.Key(K); d.Key(O, 0, true); Expect("hi k Caps o = short o sign (D27)", d.text, u"कॊ"); }
        { Doc d(L); d.Key(K, 0, true); d.Key(I, SH, true); Expect("hi Caps k Caps I = normal (D27)", d.text, u"की"); }
        { Doc d(L); d.Key(K, 0, true); d.Key(I, 0, true); Expect("hi Caps k i = normal (D27)", d.text, u"कि"); }
        { Doc d(L); d.Key(K); d.Key(XK, SH); Expect("hi k Shift+X = qa (nukta, D26)", d.text, u"क़"); }
        { Doc d(L); d.Key(K); d.Key(XK, SH); d.Key(A, SH); Expect("hi qaa", d.text, u"क़ा"); }
        { Doc d(L); d.Key(R_, SH); d.Key(XK, SH); Expect("hi R Shift+X = vocalic RR", d.text, u"ॠ"); }
        { Doc d(L); d.Key(K); d.Key(R_, SH); d.Key(XK, SH); Expect("hi k R Shift+X", d.text, u"कॄ"); }
        { Doc d(L); d.Key(E, SH); d.Key(XK, SH); Expect("hi E Shift+X = candra a", d.text, u"ॲ"); }
        { Doc d(L); d.Key(XK, SH); Expect("hi Shift+X alone writes nothing", d.text, u""); }
    { Doc d(L); d.Key(0x2B); d.Key(0x2B, SH); d.Key(0x2B, 0, true); Expect("hi \\ = om, | , Caps \\ (D31)", d.text, u"ॐ|\\"); }
    { Doc d(L); d.Key(0x34); d.Key(0x34); Expect("hi . . = double danda (D32)", d.text, u"॥"); }
        { Doc d(L); d.Key(0x34); d.Key(0x34, 0, true); d.Key(0x34, SH, true); Expect("hi . = danda, Caps . (D27)", d.text, u"।.॥"); }
        { Doc d(L); d.Key(0x35); d.Key(0x35, 0, true); d.Key(0x2C); Expect("hi / = nga, Caps /, z = nya (D27)", d.text, u"ङ/ञ"); }
        ExpectBool("hi AltGr+. unused (D27)", Doc(L).eng.WouldHandle({0x34, false, 0xBE, ALTGR, false}), false);
        { Doc d(L); d.Key(X); Expect("hi x = ssa (D26)", d.text, u"ष"); }
        { Doc d(L); d.Key(K); d.Key(F); d.Key(X); Expect("hi ksha", d.text, u"क्ष"); }
        { Doc d(L); d.Key(0x03, SH); d.Key(0x03, SH, true); Expect("hi rupee, Caps Shift+2 @ (D27)", d.text, u"₹@"); }
        { Doc d(L); d.Key(0x09, SH); Expect("hi Shift+8 candrabindu", d.text, u"ँ"); }
        { Doc d(L); d.Key(0x07, SH); Expect("hi Shift+6 ZWNJ", d.text, u"‌"); }
        { Doc d(L); d.Key(M_); d.Key(E); d.Key(R_); d.Key(A, SH); Expect("hi mera", d.text, u"मेरा"); }
        { Doc d(L); d.Key(Y, SH); Expect("hi Y = ai", d.text, u"ऐ"); }
        { Doc d(L); d.Key(K); d.Key(V, SH); Expect("hi k V = au sign", d.text, u"कौ"); }
        ExpectBool("hi Space passes", Doc(L).eng.WouldHandle({SPACE, false, 0x20, 0, false}), false);
    }
    {  // Telugu
        const LayoutDef& L = t_te::kLayout;
        { Doc d(L); d.Key(K); d.Key(E); Expect("te ke", d.text, u"కె"); }
        { Doc d(L); d.Key(R_); d.Key(XK); Expect("te r x = rra", d.text, u"ఱ"); }
        { Doc d(L); d.Key(C); d.Key(XK); Expect("te c x = tsa", d.text, u"ౘ"); }
        { Doc d(L); d.Key(COMMA, SH); Expect("te < = tsa", d.text, u"ౘ"); }
        { Doc d(L); d.Key(K); d.Key(XK); Expect("te k x: no nukta", d.text, u"క"); }
        { Doc d(L); d.Key(R_); d.Key(XK); d.Key(I); Expect("te rra + matra", d.text, u"ఱి"); }
    }
    {  // Tamil
        const LayoutDef& L = t_ta::kLayout;
        { Doc d(L); d.Key(N_); d.Key(XK); Expect("ta n x = nnna", d.text, u"ன"); }
        { Doc d(L); d.Key(L_, SH); d.Key(XK); Expect("ta L x = llla", d.text, u"ழ"); }
        { Doc d(L); d.Key(T_); d.Key(M_); d.Key(I); d.Key(COMMA + 1, SH); d.Key(F);
          Expect("ta tamiz", d.text, u"தமிழ்"); }
        { Doc d(L); d.Key(R_, SH); Expect("ta Shift+R = rra", d.text, u"ற"); }
        { Doc d(L); d.Key(0x09, SH); Expect("ta Shift+8 = *", d.text, u"*"); }
    }
    {  // Malayalam
        const LayoutDef& L = t_ml::kLayout;
        { Doc d(L); d.Key(K); d.Key(E, SH); d.Key(R_); d.Key(L_, SH);
          Expect("ml kerala", d.text, u"കേരള"); }
        { Doc d(L); d.Key(R_); d.Key(XK); Expect("ml r x = rra", d.text, u"റ"); }
        { Doc d(L); d.Key(R_, SH); d.Key(XK); Expect("ml R x = vocalic RR", d.text, u"ൠ"); }
    }
    {  // Punjabi (Gurmukhi)
        const LayoutDef& L = t_pa::kLayout;
        { Doc d(L); d.Key(K); d.Key(E); Expect("pa ke", d.text, u"ਕੇ"); }
        { Doc d(L); d.Key(0x1F, SH); d.Key(A, SH); Expect("pa sha + aa (nukta form)", d.text, u"ਸ਼ਾ"); }
        { Doc d(L); d.Key(COMMA, SH); Expect("pa < = tippi", d.text, u"ੰ"); }
        { Doc d(L); d.Key(0x34); d.Key(0x34); Expect("pa . . = double danda (D32)", d.text, u"॥"); }
    }
    {  // Gujarati
        const LayoutDef& L = t_gu::kLayout;
        { Doc d(L); d.Key(K); d.Key(O, SH); Expect("gu k O = candra o sign", d.text, u"કૉ"); }
        { Doc d(L); d.Key(J); d.Key(XK); Expect("gu j x = za", d.text, u"જ઼"); }
    }
    {  // Bengali / Assamese
        const LayoutDef& L = t_bn::kLayout;
        { Doc d(L); d.Key(Y, SH); Expect("bn Y = yya (canonical)", d.text, u"য়"); }
        { Doc d(L); d.Key(0x34); d.Key(0x34); Expect("bn . . = double danda (D32)", d.text, u"॥"); }
        { Doc d(L); d.Key(T_); d.Key(XK); Expect("bn t x = khanda ta", d.text, u"ৎ"); }
        { Doc d(L); d.Key(K); d.Key(E, SH); Expect("bn k E = ai sign", d.text, u"কৈ"); }
        { Doc d(L); d.Key(V, SH); d.Key(I); Expect("bn Assamese ra + i", d.text, u"ৰি"); }
    }
    {  // Odia
        const LayoutDef& L = t_or::kLayout;
        { Doc d(L); d.Key(K); d.Key(I, SH); Expect("or k I", d.text, u"କୀ"); }
        { Doc d(L); d.Key(V, SH); d.Key(A, SH); Expect("or wa + aa", d.text, u"ୱା"); }
    }
}

// D16: with the keyboard layout DLL active, only context keys stay with the engine
void LayoutAssist() {
    constexpr unsigned XK = X;
    {
        Engine e(t_kn::kLayout);
        e.SetLayoutAssist(true);
        ExpectBool("kn assist: k is the layout's", e.WouldHandle({K, false, 'K', 0, false}), false);
        ExpectBool("kn assist: e is a context key", e.WouldHandle({E, false, 'E', 0, false}), true);
        ExpectBool("kn assist: Shift+V (au) is a context key", e.WouldHandle({V, false, 'V', SH, false}), true);
        ExpectBool("kn assist: v (va) is the layout's", e.WouldHandle({V, false, 'V', 0, false}), false);
        ExpectBool("kn assist: AltGr+K is the layout's", e.WouldHandle({K, false, 'K', ALTGR, false}), false);
        Expect("kn layout types k", e.LayoutText({K, false, 'K', 0, false}), u"ಕ");
        Expect("kn layout types e as matra", e.LayoutText({E, false, 'E', 0, false}), u"ೆ");
        Expect("kn layout types a as standalone", e.LayoutText({A, false, 'A', 0, false}), u"ಅ");
        Expect("kn layout ligature (Caps k)", e.LayoutText({K, false, 'K', 0, true}), u"ಕ್ಷ");
        // the engine still decides the vowel from the text before the caret
        Expect("kn assist k|e", e.OnKey({E, false, 'E', 0, false}, u"ಕ").text, u"ೆ");
        Expect("kn assist e alone", e.OnKey({E, false, 'E', 0, false}, u"").text, u"ಎ");
    }
    {
        Engine e(t_sa::kLayout);
        e.SetLayoutAssist(true);
        ExpectBool("sa assist: Caps+a (SGCap row) is the layout's", e.WouldHandle({A, false, 'A', 0, true}), false);
        ExpectBool("sa assist: a is a context key", e.WouldHandle({A, false, 'A', 0, false}), true);
        ExpectBool("sa assist: Ctrl+J is the layout's", e.WouldHandle({J, false, 'J', CTRL, false}), false);
    }
    {
        Engine e(t_hi::kLayout);
        e.SetLayoutAssist(true);
        ExpectBool("hi assist: Shift+X is a context key (D26)", e.WouldHandle({XK, false, 'X', SH, false}), true);
        ExpectBool("hi assist: x (ssa) is the layout's", e.WouldHandle({XK, false, 'X', 0, false}), false);
        Expect("hi assist k|Shift+X = nukta", e.OnKey({XK, false, 'X', SH, false}, u"क").text, u"़");
    }
}

// D21: the "my keys" file and the engine using it
void MyKeys() {
    std::vector<std::string> errs;
    const std::string file =
        "\xEF\xBB\xBF# comment\n"
        "Shift+7 = &\n"
        "AltGr+q = U+0CDE\n"
        "Shift+E = \xE0\xB2\x8F / U+0CC7\n"            // ಏ / ೇ
        "Shift+8 = nothing\n"
        "K = U+0C95 U+0CCD U+0CB7\n"                    // capital K = Shift+k: ಕ್ಷ
        "= = +\n"                                       // the key = types +
        "Shift+= = U+0CBC\n"
        "frog = x\n"                                    // unknown key
        "j = U+ZZZZ\n"                                  // broken value
        "Shift+7 = %\n";                                // later line wins
    std::vector<CustomKey> keys = ParseCustomKeys(file, &errs);
    ExpectBool("mykeys: 2 errors", errs.size() == 2, true);
    ExpectBool("mykeys: 7 keys", keys.size() == 7, true);
    auto find = [&](uint8_t sc, uint8_t st) -> const CustomKey* {
        for (const CustomKey& k : keys) if (k.sc == sc && k.state == st) return &k;
        return nullptr;
    };
    const CustomKey* s7 = find(0x08, 1);
    Expect("mykeys: Shift+7 later line", s7 ? s7->text : u"-", u"%");
    const CustomKey* q = find(0x10, 6);
    Expect("mykeys: AltGr+q code point", q ? q->text : u"-", u"ೞ");
    const CustomKey* e = find(E, 1);
    ExpectBool("mykeys: Shift+E vowel", e && e->vowel, true);
    Expect("mykeys: Shift+E matra", e ? e->matra : u"-", u"ೇ");
    const CustomKey* s8 = find(0x09, 1);
    Expect("mykeys: nothing", s8 ? s8->text : u"-", u"");
    const CustomKey* kk = find(K, 1);
    Expect("mykeys: capital K = Shift+k", kk ? kk->text : u"-", u"ಕ್ಷ");
    const CustomKey* eq = find(0x0D, 0);
    Expect("mykeys: key =", eq ? eq->text : u"-", u"+");
    ExpectBool("mykeys: key Shift+=", find(0x0D, 1) != nullptr, true);

    // written and read back unchanged
    std::vector<std::string> errs2;
    std::vector<CustomKey> again = ParseCustomKeys(FormatCustomKeys(keys, "Kannada"), &errs2);
    bool same = errs2.empty() && again.size() == keys.size();
    for (size_t i = 0; same && i < keys.size(); ++i)
        same = again[i].sc == keys[i].sc && again[i].state == keys[i].state && again[i].vowel == keys[i].vowel &&
               again[i].text == keys[i].text && again[i].matra == keys[i].matra;
    ExpectBool("mykeys: format and parse again", same, true);
    ExpectBool("mykeys: key name", KeyName(0x08, 7) == "Shift+AltGr+7", true);

    // the engine: my keys win, vowels follow the matra rule, also with the layout active
    const LayoutDef& L = t_kn::kLayout;
    {
        // with our layout active the layout types k; the text service passes what is before the caret
        Engine en(L);
        en.SetLayoutAssist(true);
        en.SetCustomKeys(keys);
        Expect("mykeys assist: Shift+E after ka", en.OnKey({E, false, 'E', SH, false}, u"ಕ").text, u"ೇ");
        Expect("mykeys assist: Shift+E alone", en.OnKey({E, false, 'E', SH, false}, u"").text, u"ಏ");
        ExpectBool("mykeys assist: AltGr+q handled", en.WouldHandle({0x10, false, 'Q', ALTGR, false}), true);
    }
    for (bool assist : {false}) {
        Doc d(L);
        d.eng.SetLayoutAssist(assist);
        d.eng.SetCustomKeys(keys);
        d.Key(0x08, SH);
        d.Key(E, SH);           // after %: standalone ಏ
        d.Key(K);
        d.Key(E, SH);           // after ಕ: matra ೇ
        d.Key(0x10, ALTGR);
        d.Key(0x09, SH);        // nothing
        Expect(assist ? "mykeys engine (layout active)" : "mykeys engine", d.text, u"%ಏಕೇೞ");
        ExpectBool("mykeys: Shift+7 handled", d.eng.WouldHandle({0x08, false, '7', SH, false}), true);
        ExpectBool("mykeys: Ctrl+7 not", d.eng.WouldHandle({0x08, false, '7', CTRL, false}), false);
    }
    { Doc d(L); d.eng.SetCustomKeys({}); d.Key(K); d.Key(E); Expect("mykeys: none = normal", d.text, u"ಕೆ"); }
}

}  // namespace

// D28: no keyboard types a letter with AltGr or Ctrl (only control codes such as Ctrl+[).
void NoAltGrCtrl() {
    const LayoutDef* all[] = {&t_kn::kLayout, &t_sa::kLayout, &t_hi::kLayout, &t_te::kLayout, &t_ta::kLayout,
                              &t_ml::kLayout, &t_pa::kLayout, &t_gu::kLayout, &t_bn::kLayout, &t_or::kLayout};
    int found = 0;
    for (const LayoutDef* l : all)
        for (size_t i = 0; i < l->keyCount; ++i)
            for (int st : {2, 3, 6, 7}) {
                const char16_t* s = l->keys[i].out[st];
                if (s && s[0] >= 0x20) {
                    ++found;
                    std::printf("  letter on state %d, scan %02X: %04X\n", st, l->keys[i].sc, unsigned(s[0]));
                }
            }
    ExpectBool("no letters on AltGr / Ctrl (D28)", found == 0, true);
}

// D36: the vowel rule for the text the keyboard reads before the caret (the document, or
// its own memory after a caret move). The E key gives the independent vowel everywhere
// except right after a consonant (or consonant + nukta), where it gives the matra.
void VowelContexts() {
    struct Ctx { const char* name; const char16_t* before; bool matra; };
    const Ctx kn[] = {
        {"start of text", u"", false},
        {"after space", u"ಕ ", false},
        {"after new line", u"ಕ\n", false},
        {"after CR LF", u"ಕ\r\n", false},
        {"after tab", u"ಕ\t", false},
        {"after comma", u"ಕ,", false},
        {"after full stop", u"ಕ.", false},
        {"after question mark", u"ಕ?", false},
        {"after quote", u"ಕ”", false},
        {"after bracket", u"(", false},
        {"after digit", u"೧", false},
        {"after Latin letter", u"k", false},
        {"after independent vowel", u"ಎ", false},
        {"after matra", u"ಕೆ", false},
        {"after long matra", u"ಕಾ", false},
        {"after anusvara", u"ಕಂ", false},
        {"after visarga", u"ಕಃ", false},
        {"after virama", u"ಕ್", false},
        {"after virama + ZWNJ", u"ಕ್‌", false},
        {"after avagraha", u"ಽ", false},
        {"after consonant", u"ಕ", true},
        {"after consonant in a word", u"ಅಕ", true},
        {"after conjunct", u"ಕ್ಷ", true},
        {"after consonant + nukta", u"ಜ಼", true},
    };
    for (const Ctx& c : kn) {
        Engine eng(t_kn::kLayout);
        KeyInput k;
        k.sc = E;
        KeyResult r = eng.OnKey(k, c.before);
        std::string name = std::string("kn E ") + c.name;
        ExpectBool((name + ": handled").c_str(), r.handled, true);
        Expect(name.c_str(), r.text, c.matra ? u"ೆ" : u"ಎ");
        ExpectBool((name + ": EndsWithConsonant").c_str(), eng.EndsWithConsonant(c.before), c.matra);
    }
    const Ctx sa[] = {
        {"start of text", u"", false},
        {"after space", u"क ", false},
        {"after new line", u"क\n", false},
        {"after danda", u"क।", false},
        {"after independent vowel", u"ए", false},
        {"after matra", u"कि", false},
        {"after virama", u"क्", false},
        {"after anusvara", u"कं", false},
        {"after consonant", u"क", true},
        {"after consonant + nukta", u"ज़", true},
    };
    for (const Ctx& c : sa) {
        Engine eng(t_sa::kLayout);
        KeyInput k;
        k.sc = E;
        KeyResult r = eng.OnKey(k, c.before);
        Expect((std::string("sa E ") + c.name).c_str(), r.text, c.matra ? u"े" : u"ए");
    }
    // after the caret moves (click, arrow, focus change) the keyboard forgets what it typed
    // and reads the document again: a vowel after a space or at a line start is independent
    { Doc d(t_kn::kLayout); d.Key(K); d.Key(E); d.Other(); d.Key(E); Expect("kn KE click E", d.text, u"ಕೆಎ"); }
    { Doc d(t_kn::kLayout); d.Key(K); d.Key(F); d.Other(); d.Key(E); Expect("kn K virama click E", d.text, u"ಕ್ಎ"); }
}

int main() {
    NoAltGrCtrl();
    MyKeys();
    LayoutAssist();
    Kannada();
    Sanskrit();
    Charts();
    VowelContexts();
    std::printf("%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
