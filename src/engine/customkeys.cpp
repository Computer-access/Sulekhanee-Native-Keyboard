// "My keys" file (D21). See customkeys.h.
#include "customkeys.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace sulekhani {

const EditableKey kEditableKeys[] = {
    {0x29, "`"}, {0x02, "1"}, {0x03, "2"}, {0x04, "3"}, {0x05, "4"}, {0x06, "5"}, {0x07, "6"},
    {0x08, "7"}, {0x09, "8"}, {0x0A, "9"}, {0x0B, "0"}, {0x0C, "-"}, {0x0D, "="},
    {0x10, "q"}, {0x11, "w"}, {0x12, "e"}, {0x13, "r"}, {0x14, "t"}, {0x15, "y"}, {0x16, "u"},
    {0x17, "i"}, {0x18, "o"}, {0x19, "p"}, {0x1A, "["}, {0x1B, "]"}, {0x2B, "\\"},
    {0x1E, "a"}, {0x1F, "s"}, {0x20, "d"}, {0x21, "f"}, {0x22, "g"}, {0x23, "h"}, {0x24, "j"},
    {0x25, "k"}, {0x26, "l"}, {0x27, ";"}, {0x28, "'"},
    {0x2C, "z"}, {0x2D, "x"}, {0x2E, "c"}, {0x2F, "v"}, {0x30, "b"}, {0x31, "n"}, {0x32, "m"},
    {0x33, ","}, {0x34, "."}, {0x35, "/"},
};
const size_t kEditableKeyCount = sizeof(kEditableKeys) / sizeof(kEditableKeys[0]);

namespace {

std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    return s.substr(a, b - a);
}

bool IsMark(char16_t c) {
    // combining marks of the Indic blocks (matras, virama, nukta, anusvara...) and
    // format characters: shown as U+XXXX so the file stays readable
    if (c == 0x200C || c == 0x200D) return true;
    if (c < 0x0900 || c > 0x0DFF) return false;
    const unsigned off = (c - 0x0900) & 0x7F;
    return off <= 0x03 || (off >= 0x3A && off <= 0x4F && off != 0x3D) || (off >= 0x51 && off <= 0x57) ||
           off == 0x62 || off == 0x63 || off == 0x70 || off == 0x71 || off == 0x75;
}

}  // namespace

std::string ToUtf8(const std::u16string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        uint32_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size()) c = 0x10000 + ((c - 0xD800) << 10) + (s[++i] - 0xDC00);
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xC0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xE0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (c & 0x3F));
        }
    }
    return out;
}

std::u16string FromUtf8(const std::string& s) {
    std::u16string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char b = static_cast<unsigned char>(s[i]);
        uint32_t c;
        int n;
        if (b < 0x80) { c = b; n = 1; }
        else if ((b >> 5) == 6) { c = b & 0x1F; n = 2; }
        else if ((b >> 4) == 14) { c = b & 0x0F; n = 3; }
        else if ((b >> 3) == 30) { c = b & 0x07; n = 4; }
        else { ++i; continue; }  // broken byte: skipped
        if (i + n > s.size()) break;
        for (int k = 1; k < n; ++k) c = (c << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        i += n;
        if (c >= 0x10000) {
            c -= 0x10000;
            out += static_cast<char16_t>(0xD800 + (c >> 10));
            out += static_cast<char16_t>(0xDC00 + (c & 0x3FF));
        } else {
            out += static_cast<char16_t>(c);
        }
    }
    return out;
}

std::string KeyName(uint8_t sc, uint8_t state) {
    for (size_t i = 0; i < kEditableKeyCount; ++i) {
        if (kEditableKeys[i].sc != sc) continue;
        std::string base = kEditableKeys[i].name;
        switch (state) {
        case 0: return base;
        case 1: return "Shift+" + base;
        case 6: return "AltGr+" + base;
        case 7: return "Shift+AltGr+" + base;
        default: return "";
        }
    }
    return "";
}

bool ParseKeyName(const std::string& nameIn, uint8_t* sc, uint8_t* state) {
    std::string name = Trim(nameIn);
    uint8_t st = 0;
    for (;;) {
        std::string low = Lower(name);
        if (low.rfind("shift+", 0) == 0 && name.size() > 6) { st |= 1; name = name.substr(6); continue; }
        if (low.rfind("altgr+", 0) == 0 && name.size() > 6) { st |= 6; name = name.substr(6); continue; }
        if (low.rfind("ctrl+alt+", 0) == 0 && name.size() > 9) { st |= 6; name = name.substr(9); continue; }
        break;
    }
    // "Shift+K" and "K" (capital) both mean Shift+k
    if (name.size() == 1 && name[0] >= 'A' && name[0] <= 'Z') {
        st |= 1;
        name[0] = static_cast<char>(name[0] - 'A' + 'a');
    }
    for (size_t i = 0; i < kEditableKeyCount; ++i) {
        if (name == kEditableKeys[i].name) {
            *sc = kEditableKeys[i].sc;
            *state = st;
            return true;
        }
    }
    return false;
}

bool ParseValue(const std::string& in, std::u16string* out) {
    out->clear();
    std::string v = Trim(in);
    if (Lower(v) == "nothing") return true;
    // tokens separated by spaces; a token "U+XXXX" is a code point, anything else literal
    size_t i = 0;
    bool any = false;
    while (i < v.size()) {
        while (i < v.size() && v[i] == ' ') ++i;
        if (i >= v.size()) break;
        size_t j = v.find(' ', i);
        if (j == std::string::npos) j = v.size();
        std::string tok = v.substr(i, j - i);
        i = j;
        if (tok.size() > 2 && (tok[0] == 'U' || tok[0] == 'u') && tok[1] == '+') {
            unsigned long cp = 0;
            size_t k = 2;
            for (; k < tok.size() && std::isxdigit(static_cast<unsigned char>(tok[k])); ++k)
                cp = cp * 16 + static_cast<unsigned long>(std::isdigit(static_cast<unsigned char>(tok[k]))
                                                              ? tok[k] - '0'
                                                              : std::tolower(static_cast<unsigned char>(tok[k])) - 'a' + 10);
            if (k != tok.size() || k < 3 || k > 8 || cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
                return false;
            if (cp >= 0x10000) {
                cp -= 0x10000;
                *out += static_cast<char16_t>(0xD800 + (cp >> 10));
                *out += static_cast<char16_t>(0xDC00 + (cp & 0x3FF));
            } else {
                *out += static_cast<char16_t>(cp);
            }
        } else {
            *out += FromUtf8(tok);
        }
        any = true;
    }
    return any;
}

std::string FormatValue(const std::u16string& s) {
    if (s.empty()) return "nothing";
    std::string out;
    std::u16string run;  // literal characters waiting
    auto flushRun = [&]() {
        if (run.empty()) return;
        if (!out.empty()) out += ' ';
        out += ToUtf8(run);
        run.clear();
    };
    for (char16_t c : s) {
        if (IsMark(c) || c == u' ' || c < 0x20) {
            flushRun();
            char b[12];
            std::snprintf(b, sizeof b, "U+%04X", static_cast<unsigned>(c));
            if (!out.empty()) out += ' ';
            out += b;
        } else {
            run += c;
        }
    }
    flushRun();
    // a value made only of letters that look like "U+..." or "nothing" stays literal enough
    return out;
}

std::vector<CustomKey> ParseCustomKeys(const std::string& textIn, std::vector<std::string>* errors) {
    std::vector<CustomKey> keys;
    std::string text = textIn;
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF)
        text = text.substr(3);  // UTF-8 BOM (Notepad)
    size_t pos = 0;
    int lineNo = 0;
    auto err = [&](const std::string& m) {
        if (errors) errors->push_back("line " + std::to_string(lineNo) + ": " + m);
    };
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = Trim(text.substr(pos, end - pos));
        pos = end + 1;
        ++lineNo;
        if (line.empty() || line[0] == '#') continue;
        // the key name never contains '=' except the key "=" itself ("= = x", "Shift+= = x")
        size_t eq = line.find('=', line.size() > 1 && line[0] == '=' ? 1 : 0);
        if (eq != std::string::npos && eq > 0 && line[eq - 1] == '+' ) eq = line.find('=', eq + 1);
        if (eq == std::string::npos) { err("no '=' in \"" + line + "\""); continue; }
        CustomKey k;
        if (!ParseKeyName(line.substr(0, eq), &k.sc, &k.state)) {
            err("unknown key \"" + Trim(line.substr(0, eq)) + "\"");
            continue;
        }
        std::string value = Trim(line.substr(eq + 1));
        size_t slash = value.find(" / ");
        if (slash != std::string::npos) {
            k.vowel = true;
            if (!ParseValue(value.substr(0, slash), &k.text) || !ParseValue(value.substr(slash + 3), &k.matra)) {
                err("cannot read the letters \"" + value + "\"");
                continue;
            }
        } else if (!ParseValue(value, &k.text)) {
            err("cannot read the letters \"" + value + "\"");
            continue;
        }
        keys.erase(std::remove_if(keys.begin(), keys.end(),
                                  [&](const CustomKey& o) { return o.sc == k.sc && o.state == k.state; }),
                   keys.end());
        keys.push_back(k);
        if (end == text.size()) break;
    }
    return keys;
}

std::string FormatCustomKeys(const std::vector<CustomKey>& keys, const std::string& language) {
    std::string out =
        "# Sulekhanee Native Keyboard - changed keys for " + language + "\n"
        "# Made with Sulekhanee Settings, Edit layout. One key per line:\n"
        "#   Shift+7 = &                 a letter\n"
        "#   AltGr+q = U+0CDE            a code\n"
        "#   Shift+E = U+0C8F / U+0CC7   a vowel / its matra\n"
        "#   Shift+8 = nothing           no letter\n"
        "# Keys not listed keep their default.\n";
    for (const CustomKey& k : keys) {
        std::string name = KeyName(k.sc, k.state);
        if (name.empty()) continue;
        out += name + " = " + FormatValue(k.text);
        if (k.vowel) out += " / " + FormatValue(k.matra);
        out += "\n";
    }
    return out;
}

}  // namespace sulekhani
