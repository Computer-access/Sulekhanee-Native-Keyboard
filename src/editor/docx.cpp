#include "docx.h"

namespace sulekhani::editor {

namespace {

void Put16(std::string* s, uint32_t v) {
    s->push_back(static_cast<char>(v & 0xFF));
    s->push_back(static_cast<char>((v >> 8) & 0xFF));
}
void Put32(std::string* s, uint32_t v) {
    Put16(s, v & 0xFFFF);
    Put16(s, v >> 16);
}

// Text for XML element content and attribute values.
std::string Xml(std::u16string_view s) {
    std::string out;
    for (const char c : Utf8(s)) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default:
            // control characters are not allowed in XML 1.0 (tab, CR, LF are handled by the caller)
            if (static_cast<unsigned char>(c) >= 0x20) out.push_back(c);
        }
    }
    return out;
}

std::string XmlAscii(const std::string& s) {
    std::u16string w(s.begin(), s.end());
    return Xml(w);
}

// One paragraph: runs of text separated by <w:tab/>.
void Paragraph(std::string* body, std::u16string_view line) {
    *body += "<w:p>";
    if (!line.empty()) {
        *body += "<w:r>";
        size_t start = 0;
        while (true) {
            const size_t tab = line.find(u'\t', start);
            const std::u16string_view part = line.substr(start, tab == std::u16string_view::npos ? tab : tab - start);
            if (!part.empty()) *body += "<w:t xml:space=\"preserve\">" + Xml(part) + "</w:t>";
            if (tab == std::u16string_view::npos) break;
            *body += "<w:tab/>";
            start = tab + 1;
        }
        *body += "</w:r>";
    }
    *body += "</w:p>";
}

}  // namespace

std::string Utf8(std::u16string_view s) {
    std::string out;
    out.reserve(s.size() * 3);
    for (size_t i = 0; i < s.size(); ++i) {
        uint32_t c = s[i];
        if (c >= 0xD800 && c <= 0xDBFF && i + 1 < s.size() && s[i + 1] >= 0xDC00 && s[i + 1] <= 0xDFFF) {
            c = 0x10000 + ((c - 0xD800) << 10) + (s[i + 1] - 0xDC00);
            ++i;
        } else if (c >= 0xD800 && c <= 0xDFFF) {
            c = 0xFFFD;
        }
        if (c < 0x80) {
            out.push_back(static_cast<char>(c));
        } else if (c < 0x800) {
            out.push_back(static_cast<char>(0xC0 | (c >> 6)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            out.push_back(static_cast<char>(0xE0 | (c >> 12)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        } else {
            out.push_back(static_cast<char>(0xF0 | (c >> 18)));
            out.push_back(static_cast<char>(0x80 | ((c >> 12) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | ((c >> 6) & 0x3F)));
            out.push_back(static_cast<char>(0x80 | (c & 0x3F)));
        }
    }
    return out;
}

uint32_t Crc32(std::string_view data) {
    static uint32_t table[256];
    static bool ready = false;
    if (!ready) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        ready = true;
    }
    uint32_t crc = 0xFFFFFFFFu;
    for (unsigned char b : data) crc = table[(crc ^ b) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFu;
}

std::string MakeZip(const std::vector<ZipEntry>& entries, uint16_t dosTime, uint16_t dosDate) {
    std::string out, central;
    for (const ZipEntry& e : entries) {
        const uint32_t crc = Crc32(e.data);
        const uint32_t size = static_cast<uint32_t>(e.data.size());
        const uint32_t offset = static_cast<uint32_t>(out.size());
        // local file header
        Put32(&out, 0x04034B50);
        Put16(&out, 10);  // version needed: 1.0 (stored)
        Put16(&out, 0);   // flags
        Put16(&out, 0);   // method: stored
        Put16(&out, dosTime);
        Put16(&out, dosDate);
        Put32(&out, crc);
        Put32(&out, size);
        Put32(&out, size);
        Put16(&out, static_cast<uint32_t>(e.name.size()));
        Put16(&out, 0);
        out += e.name;
        out += e.data;
        // central directory record
        Put32(&central, 0x02014B50);
        Put16(&central, 20);  // made by: MS-DOS, 2.0
        Put16(&central, 10);
        Put16(&central, 0);
        Put16(&central, 0);
        Put16(&central, dosTime);
        Put16(&central, dosDate);
        Put32(&central, crc);
        Put32(&central, size);
        Put32(&central, size);
        Put16(&central, static_cast<uint32_t>(e.name.size()));
        Put16(&central, 0);  // extra
        Put16(&central, 0);  // comment
        Put16(&central, 0);  // disk
        Put16(&central, 0);  // internal attributes
        Put32(&central, 0);  // external attributes
        Put32(&central, offset);
        central += e.name;
    }
    const uint32_t cdOffset = static_cast<uint32_t>(out.size());
    out += central;
    Put32(&out, 0x06054B50);
    Put16(&out, 0);
    Put16(&out, 0);
    Put16(&out, static_cast<uint32_t>(entries.size()));
    Put16(&out, static_cast<uint32_t>(entries.size()));
    Put32(&out, static_cast<uint32_t>(central.size()));
    Put32(&out, cdOffset);
    Put16(&out, 0);
    return out;
}

std::string MakeDocx(std::u16string_view text, const DocxOptions& opt, uint16_t dosTime, uint16_t dosDate) {
    const std::string xmlHead = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n";
    const std::string ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"";

    std::string body;
    size_t start = 0;
    while (true) {
        size_t end = start;
        while (end < text.size() && text[end] != u'\r' && text[end] != u'\n') ++end;
        Paragraph(&body, text.substr(start, end - start));
        if (end >= text.size()) break;
        start = end + ((text[end] == u'\r' && end + 1 < text.size() && text[end + 1] == u'\n') ? 2 : 1);
        if (start >= text.size()) {  // text ends with a line break: Word shows the empty last line too
            Paragraph(&body, u"");
            break;
        }
    }

    const std::string font = Xml(opt.font);
    const std::string size = std::to_string(opt.halfPoints);
    const std::string lang = XmlAscii(opt.lang);

    std::string document = xmlHead + "<w:document " + ns + "><w:body>" + body +
                           "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/>"
                           "<w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" "
                           "w:header=\"708\" w:footer=\"708\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>";

    std::string styles = xmlHead + "<w:styles " + ns + "><w:docDefaults><w:rPrDefault><w:rPr>"
                         "<w:rFonts w:ascii=\"" + font + "\" w:hAnsi=\"" + font + "\" w:cs=\"" + font +
                         "\" w:eastAsia=\"" + font + "\"/>"
                         "<w:sz w:val=\"" + size + "\"/><w:szCs w:val=\"" + size + "\"/>"
                         "<w:lang w:val=\"en-IN\" w:bidi=\"" + lang + "\"/>"
                         "</w:rPr></w:rPrDefault><w:pPrDefault><w:pPr>"
                         "<w:spacing w:after=\"0\" w:line=\"276\" w:lineRule=\"auto\"/>"
                         "</w:pPr></w:pPrDefault></w:docDefaults>"
                         "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/>"
                         "<w:qFormat/></w:style></w:styles>";

    std::string types = xmlHead +
                        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
                        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
                        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
                        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
                        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
                        "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
                        "</Types>";

    std::string rels = xmlHead +
                       "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                       "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
                       "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
                       "</Relationships>";

    std::string docRels = xmlHead +
                          "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
                          "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
                          "</Relationships>";

    std::string core = xmlHead +
                       "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" "
                       "xmlns:dc=\"http://purl.org/dc/elements/1.1/\">"
                       "<dc:title>" + Xml(opt.title) + "</dc:title>"
                       "<dc:language>" + lang + "</dc:language>"
                       "<dc:creator>Sulekhanee Editor</dc:creator></cp:coreProperties>";

    return MakeZip({{"[Content_Types].xml", types},
                    {"_rels/.rels", rels},
                    {"word/document.xml", document},
                    {"word/_rels/document.xml.rels", docRels},
                    {"word/styles.xml", styles},
                    {"docProps/core.xml", core}},
                   dosTime, dosDate);
}

}  // namespace sulekhani::editor
