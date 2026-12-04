// "My keys" (D21): the user's own key changes, kept in a small UTF-8 text file
// per language (%APPDATA%\Sulekhanee\keys_<id>.txt), written by Sulekhanee
// Settings and read by the text service. Pure C++17, no Windows headers.
//
// File format, one key per line (lines starting with # are comments):
//   Shift+7 = &                 the key types "&"
//   AltGr+q = U+0CDE            code points may be written as U+XXXX
//   Shift+E = ಏ / ೇ             a vowel: standalone vowel / matra after a consonant
//   Shift+8 = nothing           the key types nothing
// Key names: a..z, 0..9, ` - = [ ] \ ; ' , . / with Shift+, AltGr+ or Shift+AltGr+.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace sulekhani {

// Shift states used in the file: 0 plain, 1 Shift, 6 AltGr, 7 Shift+AltGr.
struct CustomKey {
    uint8_t sc = 0;         // scan code
    uint8_t state = 0;
    bool vowel = false;     // standalone `text` / `matra` after a consonant
    std::u16string text;    // what the key types (vowel: standalone); empty = nothing
    std::u16string matra;
};

// A key the editor offers.
struct EditableKey {
    uint8_t sc;
    const char* name;  // name in the file, unshifted ("k", "7", ";")
};
extern const EditableKey kEditableKeys[];
extern const size_t kEditableKeyCount;

// "Shift+k" etc. for a scan code and state; empty if the key is not editable.
std::string KeyName(uint8_t sc, uint8_t state);
// Parses a key name; false if unknown.
bool ParseKeyName(const std::string& name, uint8_t* sc, uint8_t* state);

// Parses the file. Unknown or broken lines are skipped and described in `errors`
// ("line 3: unknown key ..."). A later line for the same key wins.
std::vector<CustomKey> ParseCustomKeys(const std::string& utf8, std::vector<std::string>* errors);
// The file text for these keys (UTF-8 with a short explanation at the top).
std::string FormatCustomKeys(const std::vector<CustomKey>& keys, const std::string& language);

// Text <-> the value notation of the file.
bool ParseValue(const std::string& utf8, std::u16string* out);  // literal text and U+XXXX
std::string FormatValue(const std::u16string& s);                 // literal; U+XXXX for marks
std::string ToUtf8(const std::u16string& s);
std::u16string FromUtf8(const std::string& s);

}  // namespace sulekhani
