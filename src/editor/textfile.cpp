#include "textfile.h"

#include "docx.h"  // Utf8()

namespace sulekhani::editor {

namespace {

// Length of the UTF-8 sequence at i, or 0 when it is not valid.
size_t Utf8Seq(std::string_view b, size_t i, uint32_t* cp) {
    const unsigned char c = static_cast<unsigned char>(b[i]);
    if (c < 0x80) {
        *cp = c;
        return 1;
    }
    size_t n;
    uint32_t v, min;
    if ((c & 0xE0) == 0xC0) { n = 2; v = c & 0x1F; min = 0x80; }
    else if ((c & 0xF0) == 0xE0) { n = 3; v = c & 0x0F; min = 0x800; }
    else if ((c & 0xF8) == 0xF0) { n = 4; v = c & 0x07; min = 0x10000; }
    else return 0;
    if (i + n > b.size()) return 0;
    for (size_t k = 1; k < n; ++k) {
        const unsigned char d = static_cast<unsigned char>(b[i + k]);
        if ((d & 0xC0) != 0x80) return 0;
        v = (v << 6) | (d & 0x3F);
    }
    if (v < min || v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) return 0;
    *cp = v;
    return n;
}

void Append(std::u16string* out, uint32_t cp) {
    if (cp >= 0x10000) {
        cp -= 0x10000;
        out->push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
        out->push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
    } else {
        out->push_back(static_cast<char16_t>(cp));
    }
}

bool StartsWith(std::string_view b, const char* bom, size_t n) { return b.size() >= n && b.substr(0, n) == std::string_view(bom, n); }

}  // namespace

bool IsValidUtf8(std::string_view bytes) {
    uint32_t cp;
    for (size_t i = 0; i < bytes.size();) {
        const size_t n = Utf8Seq(bytes, i, &cp);
        if (!n) return false;
        i += n;
    }
    return true;
}

std::u16string FromUtf8Lenient(std::string_view bytes) {
    std::u16string out;
    out.reserve(bytes.size());
    uint32_t cp;
    for (size_t i = 0; i < bytes.size();) {
        const size_t n = Utf8Seq(bytes, i, &cp);
        if (n) {
            Append(&out, cp);
            i += n;
        } else {
            out.push_back(0xFFFD);
            ++i;
        }
    }
    return out;
}

Encoding DetectEncoding(std::string_view b) {
    if (StartsWith(b, "\xEF\xBB\xBF", 3)) return Encoding::Utf8Bom;
    if (StartsWith(b, "\xFF\xFE", 2)) return Encoding::Utf16Le;
    if (StartsWith(b, "\xFE\xFF", 2)) return Encoding::Utf16Be;
    // UTF-16 without a mark: many zero bytes in odd (LE) or even (BE) positions
    size_t zeroOdd = 0, zeroEven = 0;
    const size_t n = b.size() < 4096 ? b.size() : 4096;
    for (size_t i = 0; i < n; ++i)
        if (b[i] == 0) (i & 1 ? zeroOdd : zeroEven)++;
    if (n >= 4 && zeroOdd > n / 4 && zeroEven == 0) return Encoding::Utf16Le;
    if (n >= 4 && zeroEven > n / 4 && zeroOdd == 0) return Encoding::Utf16Be;
    if (IsValidUtf8(b)) return Encoding::Utf8;
    return Encoding::Ansi;
}

bool Decode(std::string_view b, Encoding enc, std::u16string* out) {
    out->clear();
    switch (enc) {
    case Encoding::Utf8:
    case Encoding::Utf8Bom:
        if (StartsWith(b, "\xEF\xBB\xBF", 3)) b.remove_prefix(3);
        *out = FromUtf8Lenient(b);
        return true;
    case Encoding::Utf16Le:
    case Encoding::Utf16Be: {
        const bool le = enc == Encoding::Utf16Le;
        if (StartsWith(b, le ? "\xFF\xFE" : "\xFE\xFF", 2)) b.remove_prefix(2);
        out->reserve(b.size() / 2);
        for (size_t i = 0; i + 1 < b.size(); i += 2) {
            const unsigned lo = static_cast<unsigned char>(b[i]), hi = static_cast<unsigned char>(b[i + 1]);
            out->push_back(static_cast<char16_t>(le ? (lo | hi << 8) : (hi | lo << 8)));
        }
        return true;
    }
    case Encoding::Ansi:
        return false;
    }
    return false;
}

std::string Encode(std::u16string_view text, Encoding enc) {
    switch (enc) {
    case Encoding::Utf8: return Utf8(text);
    case Encoding::Utf8Bom: return "\xEF\xBB\xBF" + Utf8(text);
    case Encoding::Utf16Le:
    case Encoding::Utf16Be: {
        const bool le = enc == Encoding::Utf16Le;
        std::string out = le ? "\xFF\xFE" : "\xFE\xFF";
        out.reserve(2 + text.size() * 2);
        for (char16_t c : text) {
            const char lo = static_cast<char>(c & 0xFF), hi = static_cast<char>(c >> 8);
            out.push_back(le ? lo : hi);
            out.push_back(le ? hi : lo);
        }
        return out;
    }
    case Encoding::Ansi: break;
    }
    return std::string();
}

std::u16string ToCrLf(std::u16string_view text) {
    std::u16string out;
    out.reserve(text.size() + text.size() / 16);
    for (size_t i = 0; i < text.size(); ++i) {
        const char16_t c = text[i];
        if (c == u'\r') {
            out += u"\r\n";
            if (i + 1 < text.size() && text[i + 1] == u'\n') ++i;
        } else if (c == u'\n') {
            out += u"\r\n";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

}  // namespace sulekhani::editor
