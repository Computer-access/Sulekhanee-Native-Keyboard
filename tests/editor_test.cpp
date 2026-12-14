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
