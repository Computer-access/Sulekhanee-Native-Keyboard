// Unit tests of the editor's pure parts (no Windows): legacy Kannada conversion,
// digits, file encodings and the .docx writer. Built and run by build.cmd.
#include <cstdio>
#include <cstring>
#include <string>

#include "docx.h"
#include "legacy.h"
#include "textfile.h"

using namespace sulekhani::editor;

static int g_failed = 0, g_passed = 0;

static std::string Show(const std::u16string& s) {
    std::string out;
    for (char16_t c : s) {
        char buf[8];
        std::snprintf(buf, sizeof buf, " %04X", static_cast<unsigned>(c));
        out += buf;
    }
    return out;
}

static void Check(bool ok, const char* what) {
    if (ok) {
        ++g_passed;
    } else {
        ++g_failed;
        std::printf("FAILED: %s\n", what);
    }
}

static void Legacy(const char* cp1252, const std::u16string& want) {
    const std::u16string got = KannadaLegacyToUnicode(Cp1252ToUnicode(cp1252));
    if (got != want) std::printf("  got%s\n  want%s\n", Show(got).c_str(), Show(want).c_str());
    Check(got == want, cp1252);
}

static void Old(std::u16string (*f)(std::u16string_view), const char* cp1252, const std::u16string& want,
                const char* what) {
    const std::u16string got = f(Cp1252ToUnicode(cp1252));
    if (got != want) std::printf("  got%s\n  want%s\n", Show(got).c_str(), Show(want).c_str());
    Check(got == want, what);
}

static uint32_t Le32(const std::string& s, size_t i) {
    return static_cast<unsigned char>(s[i]) | static_cast<unsigned char>(s[i + 1]) << 8 |
           static_cast<unsigned char>(s[i + 2]) << 16 | static_cast<uint32_t>(static_cast<unsigned char>(s[i + 3])) << 24;
}
static unsigned Le16(const std::string& s, size_t i) {
    return static_cast<unsigned char>(s[i]) | static_cast<unsigned char>(s[i + 1]) << 8;
}

// Reads a stored ZIP back: every entry's CRC must match; returns the entry or "".
static std::string ZipEntryData(const std::string& zip, const std::string& name, int* entries) {
    const size_t eocd = zip.size() - 22;
    if (zip.size() < 22 || Le32(zip, eocd) != 0x06054B50) return "<no end record>";
    *entries = static_cast<int>(Le16(zip, eocd + 10));
    size_t p = Le32(zip, eocd + 16);
    std::string found;
    for (int i = 0; i < *entries; ++i) {
        if (Le32(zip, p) != 0x02014B50) return "<bad central record>";
        const uint32_t crc = Le32(zip, p + 16), size = Le32(zip, p + 20);
        const unsigned nlen = Le16(zip, p + 28);
        const size_t local = Le32(zip, p + 42);
        const std::string n = zip.substr(p + 46, nlen);
        if (Le32(zip, local) != 0x04034B50) return "<bad local header>";
        const size_t dataAt = local + 30 + Le16(zip, local + 26) + Le16(zip, local + 28);
        const std::string data = zip.substr(dataAt, size);
        if (Crc32(data) != crc) return "<crc mismatch>";
        if (n == name) found = data;
        p += 46 + nlen + Le16(zip, p + 30) + Le16(zip, p + 32);
    }
    return found;
}

int main() {
    // Nudi / Baraha to Unicode (cases from ASCII2Unicode's change log and test files)
    Legacy("C D E F G H I\xC4 J K L M N O CA CB",
           u"\u0C85 \u0C86 \u0C87 \u0C88 \u0C89 \u0C8A \u0C8B \u0C8E \u0C8F \u0C90 \u0C92 \u0C93 \u0C94 \u0C85\u0C82 \u0C85\u0C83");
    Legacy("P\xEF P\xC0 P\xC1 Q Q\xC3 P\xC0\xC4 P\xC0\xC6 P\xC0\xC8 P\xC9 P\xC9\xC3 P\xC9\xCA P\xC9\xC6 P\xC9\xC6\xC3 P\xCB",
           u"\u0C95\u0CCD \u0C95 \u0C95\u0CBE \u0C95\u0CBF \u0C95\u0CC0 \u0C95\u0CC1 \u0C95\u0CC2 \u0C95\u0CC3 "
           u"\u0C95\u0CC6 \u0C95\u0CC7 \u0C95\u0CC8 \u0C95\u0CCA \u0C95\u0CCB \u0C95\u0CCC");
    Legacy("\xAB\x65\xC1\xD5\xA3\xC0", u"\u0CB5\u0CBF\u0C9C\u0CCD\u0C9E\u0CBE\u0CA8");          // \u0CB5\u0CBF\u0C9C\u0CCD\u0C9E\u0CBE\u0CA8
    Legacy("\xAA\xC0\xB5\xC0\xF0", u"\u0CB5\u0CB0\u0CCD\u0CB7");                              // \u0CB5\u0CB0\u0CCD\u0CB7 (arkavattu)
    Legacy("\x77\xAB\xC4\xE4", u"\u0CA4\u0CBF\u0CAE\u0CCD\u0CAE\u0CBF");                      // \u0CA4\u0CBF\u0CAE\u0CCD\u0CAE\u0CBF
    Legacy("\xA5\xC0\xC5\xB8\xC0\xDB\x50\xC0", u"\u0CAA\u0CC1\u0CB8\u0CCD\u0CA4\u0C95");       // \u0CAA\u0CC1\u0CB8\u0CCD\u0CA4\u0C95
    Legacy("\x56\xE6\x71\xEF\x55\xC9", u"\u0C97\u0CCD\u0CB0\u0CBF\u0CA1\u0CCD\u200D\u0C97\u0CC6");  // \u0C97\u0CCD\u0CB0\u0CBF\u0CA1\u0CCD\u200D\u0C97\u0CC6
    Legacy("\xAA\xC9\xC6 \xAA\xC9\xC6\xC3", u"\u0CAE\u0CCA \u0CAE\u0CCB");                     // \u0CAE\u0CCA \u0CAE\u0CCB (not \u0CB5\u0CCA \u0CB5\u0CCB)
    Legacy("12, 3!\r\n", u"12, 3!\r\n");  // digits and punctuation stay
    {
        // symbol-font code points (Word) are read as the legacy letters
        const std::u16string got = KannadaLegacyToUnicode(u"\uF050\uF0C0");
        Check(got == u"\u0C95", "U+F050 U+F0C0 = KA");
    }
    Check(Cp1252ToUnicode("\x80\x96") == u"\u20AC\u2013", "cp1252 high range");

    // D38: what did not convert before
    Legacy("Y\xEF k\xEF d\xEF \xA7\xEF \xAE\xEF \xAA\xC0\xC4\xEF Ai\xC0\xC4\xEF g\xC0h\xC4\xEF",  // halant after a full form
           u"\u0C99\u0CCD \u0C9E\u0CCD \u0C9C\u0CCD \u0CAC\u0CCD \u0CB2\u0CCD \u0CAE\u0CCD \u0CAF\u0CCD \u0C9D\u0CCD");
    Legacy("Y\xC1 Y\xC2 Y\xC2\xC3 Y\xC9 Y\xC9\xC3 Y\xC9\xCA Y\xC9\xC6 Y\xC9\xC6\xC3 Y\xCB",  // signs on \u0C99
           u"\u0C99\u0CBE \u0C99\u0CBF \u0C99\u0CC0 \u0C99\u0CC6 \u0C99\u0CC7 \u0C99\u0CC8 \u0C99\u0CCA \u0C99\u0CCB \u0C99\u0CCC");
    Legacy("k\xC1 k\xC2 k\xC9 k\xC9\xC6 k\xCB", u"\u0C9E\u0CBE \u0C9E\u0CBF \u0C9E\u0CC6 \u0C9E\u0CCA \u0C9E\u0CCC");
    Legacy("Ai\xC9\xC0\xC4 U\xC9\xC0 P\xC0\xC0 P\xC9\xC9", u"\u0CAF\u0CC6 \u0C97\u0CC6 \u0C95 \u0C95\u0CC6");  // \u00C0 typed again
    Legacy("Y\xD0", u"\u0C99\u0CCD\u0C99");                                                  // \u0C99\u0CCD\u0C99 (\u00D0)
    Legacy("\xBE\xF5\xC0 \xBE\xF5\xC1 \xBE\xC2 \xBE\xC4 \xBE\xF5\xC9 \xBF\xF5\xC0 \xBF\xC4",   // \u0CB1 \u0CDE
           u"\u0CB1 \u0CB1\u0CBE \u0CB1\u0CBF \u0CB1\u0CC1 \u0CB1\u0CC6 \u0CDE \u0CDE\u0CC1");
    Legacy("I\xC6", u"\u0CE0");                                                               // \u0CE0
    Legacy("\xB8\xC0\xCC\xF8", u"\u0CB8\u0CCD\u0C95\u0CC3");                                 // \u0CB8\u0CCD\u0C95\u0CC3 (\u00F8 under a vattakshara)
    Legacy("\xA5\xC0\xE0\xC5 \xA5\xC0\xE0\xC9\xC7", u"\u0CAA\u0CCD\u0CAA\u0CC1 \u0CAA\u0CCD\u0CAA\u0CCA");  // \u00C5 \u00C7 after a vattakshara
    // arkavattu goes before the whole conjunct: \u0C95\u0CBE\u0CB0\u0CCD\u0CAF \u0CB8\u0CBE\u0CAE\u0CB0\u0CCD\u0CA5\u0CCD\u0CAF \u0CB0\u0CCD\u0CAE\u0CCD\u0CAF\u0CBE \u0CAE\u0CBE\u0CB0\u0CCD\u0C95\u0CCD
    Legacy("P\xC1\x41i\xC0\xC4\xF0 \xB8\xC1\xAA\xC0\xC4x\xC0\xE5\xF0 \xAA\xC0i\xC1\xE5\xF0 \xAA\xC0\xC4\xC1\x50\xEF\xF0",
           u"\u0C95\u0CBE\u0CB0\u0CCD\u0CAF \u0CB8\u0CBE\u0CAE\u0CB0\u0CCD\u0CA5\u0CCD\u0CAF \u0CB0\u0CCD\u0CAE\u0CCD\u0CAF\u0CBE "
           u"\u0CAE\u0CBE\u0CB0\u0CCD\u0C95\u0CCD");
    Legacy("P\xC0\xA0Q", u"\u0C95\u00A0\u0C95\u0CBF");                                        // no-break space between words
    {
        // \u00B5 (micro sign) folded to Greek mu by other programs
        const std::u16string got = KannadaLegacyToUnicode(u"\u03BC\u00C0 \u03BC\u00C9\u00C6");
        Check(got == u"\u0CB7 \u0CB7\u0CCA", "Greek mu = SSA");
    }
    {
        // every consonant (its full form) with halant, aa, u, uu, vocalic r, anusvara, visarga,
        // every vattakshara and arkavattu: nothing of the legacy text may stay behind
        struct Cons { const char* nudi; char16_t letter; };
        const Cons cons[] = {
            {"P\xC0", 0x0C95}, {"R", 0x0C96}, {"U\xC0", 0x0C97}, {"W\xC0", 0x0C98}, {"Y", 0x0C99},
            {"Z\xC0", 0x0C9A}, {"b\xC0", 0x0C9B}, {"d", 0x0C9C}, {"g\xC0h\xC4", 0x0C9D}, {"k", 0x0C9E},
            {"l", 0x0C9F}, {"o\xC0", 0x0CA0}, {"q\xC0", 0x0CA1}, {"qs\xC0", 0x0CA2}, {"t", 0x0CA3},
            {"v\xC0", 0x0CA4}, {"x\xC0", 0x0CA5}, {"z\xC0", 0x0CA6}, {"zs\xC0", 0x0CA7}, {"\xA3\xC0", 0x0CA8},
            {"\xA5\xC0", 0x0CAA}, {"\xA5s\xC0", 0x0CAB}, {"\xA7", 0x0CAC}, {"\xA8s\xC0", 0x0CAD},
            {"\xAA\xC0\xC4", 0x0CAE}, {"Ai\xC0\xC4", 0x0CAF}, {"g\xC0", 0x0CB0}, {"\xAE", 0x0CB2},
            {"\xAA\xC0", 0x0CB5}, {"\xB1\xC0", 0x0CB6}, {"\xB5\xC0", 0x0CB7}, {"\xB8\xC0", 0x0CB8},
            {"\xBA\xC0", 0x0CB9}, {"\xBC\xC0", 0x0CB3}, {"\xBE\xF5\xC0", 0x0CB1}, {"\xBF\xF5\xC0", 0x0CDE},
        };
        const struct { const char* nudi; const char16_t* sign; } signs[] = {
            {"", u""}, {"\xEF", u"\u0CCD"}, {"\xC1", u"\u0CBE"}, {"\xC4", u"\u0CC1"}, {"\xC6", u"\u0CC2"},
            {"\xC8", u"\u0CC3"}, {"A", u"\u0C82"}, {"B", u"\u0C83"},
        };
        // vattakshara codes \u00CC..\u00EE and the consonant each stands for
        const char16_t vatt[] = {0x0C95, 0x0C96, 0x0C97, 0x0C98, 0x0C99, 0x0C9A, 0x0C9B, 0x0C9C, 0x0C9D,
                                 0x0C9E, 0x0C9F, 0x0CA0, 0x0CA1, 0x0CA2, 0x0CA3, 0x0CA4, 0x0CA5, 0x0CA6,
                                 0x0CA7, 0x0CA8, 0x0CAA, 0x0CAB, 0x0CAC, 0x0CAD, 0x0CAE, 0x0CAF, 0x0CB0,
                                 0x0CB0, 0x0CB2, 0x0CB5, 0x0CB6, 0x0CB7, 0x0CB8, 0x0CB9, 0x0CB3};
        int bad = 0;
        auto expect = [&](const std::string& nudi, const std::u16string& want) {
            const std::u16string got = KannadaLegacyToUnicode(Cp1252ToUnicode(nudi));
            if (got != want) {
                if (++bad <= 5) std::printf("  %s\n  got%s\n  want%s\n", nudi.c_str(), Show(got).c_str(), Show(want).c_str());
            }
        };
        for (const Cons& c : cons) {
            for (const auto& s : signs) {
                std::string sign = s.nudi;
                // \u0CB5 takes \u00C5 / \u00C7 for u / uu (\u00AA\u00C0\u00C4 is \u0CAE)
                if (c.letter == 0x0CB5 && sign == "\xC4") sign = "\xC5";
                if (c.letter == 0x0CB5 && sign == "\xC6") sign = "\xC7";
                expect(std::string(c.nudi) + sign, std::u16string(1, c.letter) + s.sign);
            }
            for (int v = 0; v < 35; ++v) {
                const std::string code(1, static_cast<char>(0xCC + v));
                expect(std::string(c.nudi) + code, std::u16string{c.letter, 0x0CCD, vatt[v]});
            }
            expect(std::string(c.nudi) + "\xF0", std::u16string{0x0CB0, 0x0CCD, c.letter});
        }
        Check(bad == 0, "every consonant with every sign, vattakshara and arkavattu");
    }

    // Kruti Dev 010
    Old(KrutiDevToUnicode, "dk;Z", u"\u0915\u093E\u0930\u094D\u092F", "Kruti Dev karya (reph)");
    Old(KrutiDevToUnicode, "/keZ", u"\u0927\u0930\u094D\u092E", "Kruti Dev dharma");
    Old(KrutiDevToUnicode, "fdlku", u"\u0915\u093F\u0938\u093E\u0928", "Kruti Dev kisan (short i)");
    Old(KrutiDevToUnicode, "fgUnh", u"\u0939\u093F\u0928\u094D\u0926\u0940", "Kruti Dev hindi");
    Old(KrutiDevToUnicode, "Hkkjr", u"\u092D\u093E\u0930\u0924", "Kruti Dev bharat");
    Old(KrutiDevToUnicode, "Ldwy", u"\u0938\u094D\u0915\u0942\u0932", "Kruti Dev school");
    Check(KrutiDevToUnicode(u"\uF064\uF06B") == u"\u0915\u093E", "Kruti Dev in a symbol font");
    // Bamini (Tamil)
    Old(BaminiToUnicode, "jkpo;", u"\u0BA4\u0BAE\u0BBF\u0BB4\u0BCD", "Bamini tamil");
    Old(BaminiToUnicode, "nkhop", u"\u0BAE\u0BCA\u0BB4\u0BBF", "Bamini mozhi (split o sign)");
    // Bijoy (Bengali)
    Old(BijoyToUnicode, "evsjv", u"\u09AC\u09BE\u0982\u09B2\u09BE", "Bijoy bangla");
    Old(BijoyToUnicode, "\x87mvbvi", u"\u09B8\u09CB\u09A8\u09BE\u09B0", "Bijoy sonar (o sign)");

    // digits
    Check(IndicDigitsToAscii(u"\u0CE7\u0CE8 \u0967 \u0BEF") == u"12 1 9", "Indic digits to 0-9");
    Check(AsciiDigitsToScript(u"2026 a", 0x0CE6) == u"\u0CE8\u0CE6\u0CE8\u0CEC a", "0-9 to Kannada digits");

    // encodings
    Check(DetectEncoding("abc") == Encoding::Utf8, "ASCII is UTF-8");
    Check(DetectEncoding("\xE0\xB2\x95") == Encoding::Utf8, "Kannada UTF-8");
    Check(DetectEncoding("\xEF\xBB\xBFx") == Encoding::Utf8Bom, "UTF-8 BOM");
    Check(DetectEncoding("\xFF\xFEx\0") == Encoding::Utf16Le, "UTF-16 LE BOM");
    Check(DetectEncoding(std::string("a\0b\0c\0d\0", 8)) == Encoding::Utf16Le, "UTF-16 LE without BOM");
    Check(DetectEncoding("P\xC0\xC1") == Encoding::Ansi, "Nudi bytes are ANSI");
    for (int e = 0; e < 4; ++e) {
        const std::u16string text = u"\u0C95\u0CA8\u0CCD\u0CA8\u0CA1 abc \U0001F600\r\n";
        std::u16string back;
        const Encoding enc = static_cast<Encoding>(e);
        const std::string bytes = Encode(text, enc);
        Check(Decode(bytes, enc, &back) && back == text, "encode / decode round trip");
        Check(DetectEncoding(bytes) == (enc == Encoding::Utf8 ? Encoding::Utf8 : enc), "detect what was written");
    }
    Check(FromUtf8Lenient("a\xFF" "b") == u"a\uFFFDb", "invalid UTF-8 byte");
    Check(ToCrLf(u"a\nb\rc\r\nd") == u"a\r\nb\r\nc\r\nd", "line ends to CR LF");

    // .docx
    {
        Check(Crc32("123456789") == 0xCBF43926u, "CRC-32 check value");
        DocxOptions opt;
        opt.lang = "kn-IN";
        opt.title = u"A & B";
        const std::string doc = MakeDocx(u"\u0C95\u0CA8\u0CCD\u0CA8\u0CA1\r\nx\ty <z>\r\n\r\nend\x01", opt);
        int entries = 0;
        const std::string body = ZipEntryData(doc, "word/document.xml", &entries);
        Check(entries == 6, "docx has six parts");
        Check(body.find("<w:t xml:space=\"preserve\">\xE0\xB2\x95\xE0\xB2\xA8\xE0\xB3\x8D\xE0\xB2\xA8\xE0\xB2\xA1</w:t>") !=
                  std::string::npos, "Kannada paragraph");
        Check(body.find("x</w:t><w:tab/><w:t xml:space=\"preserve\">y &lt;z&gt;</w:t>") != std::string::npos, "tab and escaping");
        Check(body.find("<w:p></w:p>") != std::string::npos, "empty line kept");
        Check(body.find('\x01') == std::string::npos, "control character left out");
        const std::string styles = ZipEntryData(doc, "word/styles.xml", &entries);
        Check(styles.find("w:cs=\"Nirmala UI\"") != std::string::npos && styles.find("w:bidi=\"kn-IN\"") != std::string::npos,
              "font and language of Indic text");
        Check(ZipEntryData(doc, "docProps/core.xml", &entries).find("<dc:title>A &amp; B</dc:title>") != std::string::npos,
              "title escaped");
        Check(!ZipEntryData(doc, "[Content_Types].xml", &entries).empty(), "content types");
    }

    std::printf("editor_test: %d passed, %d failed\n", g_passed, g_failed);
    return g_failed ? 1 : 0;
}
