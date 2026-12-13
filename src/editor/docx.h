// Word document (.docx) export. Pure C++17, no Windows headers: a small ZIP writer
// (entries stored, which every Word, LibreOffice and Google Docs version reads) and the
// four XML parts a minimal document needs.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace sulekhani::editor {

struct ZipEntry {
    std::string name;  // ASCII path inside the archive ("word/document.xml")
    std::string data;
};
// ZIP archive with the entries stored (no compression). dosTime/dosDate: MS-DOS format.
std::string MakeZip(const std::vector<ZipEntry>& entries, uint16_t dosTime = 0, uint16_t dosDate = 0x21);
uint32_t Crc32(std::string_view data);

struct DocxOptions {
    std::u16string font = u"Nirmala UI";  // used for Latin and Indic text
    int halfPoints = 28;                   // font size in half points (28 = 14 pt)
    std::string lang = "kn-IN";            // language of the Indic text (BCP-47)
    std::u16string title;                  // document title (properties), may be empty
};

// The .docx file for this plain text: one paragraph per line (CR LF, CR or LF),
// tabs kept. Characters XML cannot hold (control characters) are left out.
std::string MakeDocx(std::u16string_view text, const DocxOptions& opt, uint16_t dosTime = 0, uint16_t dosDate = 0x21);

// UTF-16 to UTF-8 (unpaired surrogates become U+FFFD).
std::string Utf8(std::u16string_view s);

}  // namespace sulekhani::editor
