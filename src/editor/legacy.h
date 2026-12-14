// Legacy font encodings to Unicode, and digit conversion. Pure C++17, no Windows headers.
//
// Kannada text typed with the Nudi ("ASCII") and Baraha ("ANSI", BRH fonts) Kannada
// fonts is stored as Latin letters whose shapes the font draws as Kannada glyph parts
// (D34). Both fonts use the same encoding, so one converter serves both. The algorithm
// and the table are a port of ASCII2Unicode by Aravinda VK (GPL-3.0-or-later),
// https://github.com/aravindavk/ascii2unicode.
#pragma once
#include <string>
#include <string_view>

namespace sulekhani::editor {

// Nudi / Baraha Kannada text (as Unicode code points of its Windows-1252 bytes, which is
// what Notepad, Word or a copy and paste give) to Unicode Kannada. Characters that are not
// part of the legacy encoding stay as they are. Symbol-font code points U+F020..U+F0FF
// (Word keeps some legacy text that way) are read as U+0020..U+00FF first.
std::u16string KannadaLegacyToUnicode(std::u16string_view text);

// Kruti Dev 010 (also DevLys 010) Hindi, Marathi or Sanskrit text to Unicode Devanagari.
// Bamini Tamil text to Unicode Tamil. Bijoy (SutonnyMJ) Bengali text to Unicode Bengali.
// Input as for KannadaLegacyToUnicode: the Windows-1252 code points the old font shows.
// Ported from legacy-fonts-to-unicode (MIT); credits in legacy_more.cpp.
std::u16string KrutiDevToUnicode(std::u16string_view text);
std::u16string BaminiToUnicode(std::u16string_view text);
std::u16string BijoyToUnicode(std::u16string_view text);

// Windows-1252 bytes to Unicode (the bytes of a Nudi or Baraha text file).
std::u16string Cp1252ToUnicode(std::string_view bytes);

// Digits of any Indic script (U+0966.. in each block) to 0-9.
std::u16string IndicDigitsToAscii(std::u16string_view text);
// 0-9 to the digits that start at `zero` (for example U+0CE6 for Kannada).
std::u16string AsciiDigitsToScript(std::u16string_view text, char16_t zero);

}  // namespace sulekhani::editor
