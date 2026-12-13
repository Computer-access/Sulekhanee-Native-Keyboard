// Text file encodings for the editor. Pure C++17, no Windows headers (ANSI, the
// Windows code page, is converted by the caller).
#pragma once
#include <string>
#include <string_view>

namespace sulekhani::editor {

enum class Encoding { Utf8 = 0, Utf8Bom = 1, Utf16Le = 2, Utf16Be = 3, Ansi = 4 };
constexpr int kEncodingCount = 5;

// What a file's bytes most likely are: a byte order mark decides; else UTF-8 when the
// bytes are valid UTF-8 (plain ASCII included); else UTF-16 LE when every second byte is
// zero in ASCII text; else ANSI.
Encoding DetectEncoding(std::string_view bytes);

// The file's text without its byte order mark. ANSI is not handled here (returns false).
// Invalid UTF-8 sequences become U+FFFD.
bool Decode(std::string_view bytes, Encoding enc, std::u16string* out);
// The bytes to write, with the byte order mark of the encoding. Not for ANSI.
std::string Encode(std::u16string_view text, Encoding enc);

bool IsValidUtf8(std::string_view bytes);
std::u16string FromUtf8Lenient(std::string_view bytes);

// Lines end with CR LF (what Windows programs expect), whatever they ended with before.
std::u16string ToCrLf(std::u16string_view text);

}  // namespace sulekhani::editor
