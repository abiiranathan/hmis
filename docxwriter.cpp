#include "docxwriter.hpp"

#include <QFile>
#include <QStringList>
#include <array>

namespace {

QString tableBordersXml() {
    return "<w:tblBorders>"
           "<w:top w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "<w:left w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "<w:bottom w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "<w:right w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "<w:insideH w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "<w:insideV w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"
           "</w:tblBorders>";
}

quint32 crc32(const QByteArray& data) {
    static const std::array<quint32, 256> table = [] {
        std::array<quint32, 256> values{};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 value = i;
            for (int bit = 0; bit < 8; ++bit) {
                value = (value & 1U) != 0U ? 0xEDB88320U ^ (value >> 1U) : value >> 1U;
            }
            values[i] = value;
        }
        return values;
    }();

    quint32 crc = 0xFFFFFFFFU;
    for (const char byte : data) {
        crc = table[(crc ^ static_cast<quint8>(byte)) & 0xFFU] ^ (crc >> 8U);
    }
    return crc ^ 0xFFFFFFFFU;
}

void appendU16(QByteArray& out, quint16 value) {
    const quint32 widened = value;
    out.append(static_cast<char>(widened & 0xFFU));
    out.append(static_cast<char>((widened >> 8U) & 0xFFU));
}

void appendU32(QByteArray& out, quint32 value) {
    out.append(static_cast<char>(value & 0xFFU));
    out.append(static_cast<char>((value >> 8U) & 0xFFU));
    out.append(static_cast<char>((value >> 16U) & 0xFFU));
    out.append(static_cast<char>((value >> 24U) & 0xFFU));
}

template <typename Entry>
bool writeStoredZip(const QString& filePath, const QList<Entry>& entries, QString* errorMessage) {
    QByteArray output;
    QByteArray centralDirectory;

    for (const Entry& entry : entries) {
        const quint32 crc = crc32(entry.data);
        const auto size = static_cast<quint32>(entry.data.size());
        const auto offset = static_cast<quint32>(output.size());
        const auto nameLength = static_cast<quint16>(entry.name.size());

        // Local file header.
        appendU32(output, 0x04034B50U);
        appendU16(output, 20);
        appendU16(output, 0);     // flags
        appendU16(output, 0);     // method: stored
        appendU16(output, 0);     // mod time
        appendU16(output, 0x21);  // mod date (1980-01-01)
        appendU32(output, crc);
        appendU32(output, size);
        appendU32(output, size);
        appendU16(output, nameLength);
        appendU16(output, 0);  // extra length
        output.append(entry.name);
        output.append(entry.data);

        // Central directory record.
        appendU32(centralDirectory, 0x02014B50U);
        appendU16(centralDirectory, 20);  // version made by
        appendU16(centralDirectory, 20);  // version needed
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0);
        appendU16(centralDirectory, 0x21);
        appendU32(centralDirectory, crc);
        appendU32(centralDirectory, size);
        appendU32(centralDirectory, size);
        appendU16(centralDirectory, nameLength);
        appendU16(centralDirectory, 0);  // extra
        appendU16(centralDirectory, 0);  // comment
        appendU16(centralDirectory, 0);  // disk start
        appendU16(centralDirectory, 0);  // internal attrs
        appendU32(centralDirectory, 0);  // external attrs
        appendU32(centralDirectory, offset);
        centralDirectory.append(entry.name);
    }

    const auto centralOffset = static_cast<quint32>(output.size());
    const auto centralSize = static_cast<quint32>(centralDirectory.size());
    const auto entryCount = static_cast<quint16>(entries.size());
    output.append(centralDirectory);

    // End of central directory.
    appendU32(output, 0x06054B50U);
    appendU16(output, 0);
    appendU16(output, 0);
    appendU16(output, entryCount);
    appendU16(output, entryCount);
    appendU32(output, centralSize);
    appendU32(output, centralOffset);
    appendU16(output, 0);

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (errorMessage != nullptr) {
            *errorMessage = file.errorString();
        }
        return false;
    }
    if (file.write(output) != output.size()) {
        if (errorMessage != nullptr) {
            *errorMessage = file.errorString();
        }
        return false;
    }
    return true;
}

}  // namespace

WordDocument::WordDocument(bool landscape)
    : m_landscape(landscape),
      m_contentWidth(landscape ? kLandscapeContentWidth : kPortraitContentWidth) {}

QVector<int> WordDocument::fitWidths(const QVector<int>& widths, int maxWidth) {
    int total = 0;
    for (const int width : widths) {
        total += width;
    }
    if (total <= maxWidth || total <= 0) {
        return widths;
    }

    QVector<int> fitted;
    fitted.reserve(widths.size());
    int used = 0;
    for (int i = 0; i < widths.size(); ++i) {
        if (i == widths.size() - 1) {
            fitted.append(maxWidth - used);
            break;
        }
        const int scaled = static_cast<int>(static_cast<qint64>(widths[i]) * maxWidth / total);
        fitted.append(scaled);
        used += scaled;
    }
    return fitted;
}

QVector<int> WordDocument::fitWidths(const QVector<int>& widths) const {
    return fitWidths(widths, m_contentWidth);
}

QString WordDocument::escapeXml(QString text) {
    text.replace('&', "&amp;");
    text.replace('<', "&lt;");
    text.replace('>', "&gt;");
    text.replace('"', "&quot;");
    text.replace('\'', "&apos;");
    return text;
}

QString WordDocument::runXml(const QString& text, bool bold, bool underline, int halfPoints,
                             bool superscript) {
    QString rPr = "<w:rPr>";
    rPr += R"(<w:rFonts w:ascii="Arial" w:hAnsi="Arial"/>)";
    if (bold) {
        rPr += "<w:b/>";
    }
    if (underline) {
        rPr += "<w:u w:val=\"single\"/>";
    }
    if (superscript) {
        rPr += "<w:vertAlign w:val=\"superscript\"/>";
    }
    rPr += QString(R"(<w:sz w:val="%1"/><w:szCs w:val="%1"/>)").arg(halfPoints);
    rPr += "</w:rPr>";

    const QStringList pieces = text.split('\n');
    QString runs;
    for (int i = 0; i < pieces.size(); ++i) {
        if (i > 0) {
            runs += QString("<w:r>%1<w:br/></w:r>").arg(rPr);
        }
        runs += QString("<w:r>%1<w:t xml:space=\"preserve\">%2</w:t></w:r>")
                    .arg(rPr, escapeXml(pieces[i]));
    }
    return runs;
}

QString WordDocument::paragraphXml(const QString& text, bool center, bool bold, bool underline,
                                   int halfPoints, bool superscript, int spacingAfter) {
    QString pPr = "<w:pPr>";
    if (center) {
        pPr += "<w:jc w:val=\"center\"/>";
    }
    pPr += QString(R"(<w:spacing w:after="%1" w:line="240" w:lineRule="auto"/>)").arg(spacingAfter);
    pPr += "</w:pPr>";
    return QString("<w:p>%1%2</w:p>")
        .arg(pPr, runXml(text, bold, underline, halfPoints, superscript));
}

QString WordDocument::cellXml(const QString& text, int widthTwips, int gridSpan, bool center,
                              bool bold, int halfPoints, bool shadeHeader, const QString& vMerge) {
    QString tcPr = QString(R"(<w:tcPr><w:tcW w:w="%1" w:type="dxa"/>)").arg(widthTwips);
    if (gridSpan > 1) {
        tcPr += QString("<w:gridSpan w:val=\"%1\"/>").arg(gridSpan);
    }
    if (!vMerge.isEmpty()) {
        tcPr += vMerge == "continue" ? QStringLiteral("<w:vMerge/>")
                                     : QString("<w:vMerge w:val=\"%1\"/>").arg(vMerge);
    }
    if (shadeHeader) {
        tcPr += R"(<w:shd w:val="clear" w:color="auto" w:fill="E7E6E6"/>)";
    }
    tcPr += "<w:vAlign w:val=\"center\"/></w:tcPr>";
    return QString("<w:tc>%1%2</w:tc>")
        .arg(tcPr, paragraphXml(text, center, bold, false, halfPoints, false, 0));
}

QString WordDocument::tableXml(const QVector<int>& widths, const QString& rowsXml) {
    QString grid;
    int totalWidth = 0;
    for (const int width : widths) {
        totalWidth += width;
        grid += QString("<w:gridCol w:w=\"%1\"/>").arg(width);
    }

    return QString(
               "<w:tbl><w:tblPr><w:tblStyle w:val=\"TableGrid\"/>"
               "<w:tblW w:w=\"%1\" w:type=\"dxa\"/><w:tblInd w:w=\"0\" w:type=\"dxa\"/>"
               "<w:tblLayout w:type=\"fixed\"/>%2</w:tblPr>"
               "<w:tblGrid>%3</w:tblGrid>%4</w:tbl>")
        .arg(totalWidth)
        .arg(tableBordersXml(), grid, rowsXml);
}

void WordDocument::addXml(const QString& xml) { m_body += xml; }

void WordDocument::addParagraph(const QString& text, bool center, bool bold, bool underline,
                                int halfPoints, bool superscript, int spacingAfter) {
    m_body += paragraphXml(text, center, bold, underline, halfPoints, superscript, spacingAfter);
}

void WordDocument::addEmptyParagraph() {
    m_body += paragraphXml("", false, false, false, 20, false, 0);
}

void WordDocument::addTable(const QVector<int>& widths, const QString& rowsXml) {
    m_body += tableXml(widths, rowsXml);
}

QString WordDocument::toXml() const {
    QString sectPr;
    if (m_landscape) {
        sectPr =
            "<w:sectPr><w:pgSz w:w=\"16838\" w:h=\"11906\" w:orient=\"landscape\"/>"
            "<w:pgMar w:top=\"648\" w:right=\"648\" w:bottom=\"648\" w:left=\"648\" "
            "w:header=\"360\" w:footer=\"360\" w:gutter=\"0\"/></w:sectPr>";
    } else {
        sectPr =
            "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/>"
            "<w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" "
            "w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
    }
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
           "<w:body>" +
           m_body + sectPr + "</w:body></w:document>";
}

DocxPackage::DocxPackage(const QString& documentXml) {
    m_entries = {
        Entry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml()},
        Entry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml()},
        Entry{.name = QByteArray("word/document.xml"), .data = documentXml.toUtf8()},
        Entry{.name = QByteArray("word/_rels/document.xml.rels"), .data = documentRelsXml()},
        Entry{.name = QByteArray("word/styles.xml"), .data = stylesXml()},
    };
}

bool DocxPackage::save(const QString& filePath, QString* errorMessage) const {
    return writeStoredZip(filePath, m_entries, errorMessage);
}

QByteArray DocxPackage::contentTypesXml() {
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" "
        "ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/>"
        "<Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" "
        "ContentType=\"application/"
        "vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" "
        "ContentType=\"application/"
        "vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "</Types>");
}

QByteArray DocxPackage::rootRelsXml() {
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" "
        "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
        "officeDocument\" "
        "Target=\"word/document.xml\"/>"
        "</Relationships>");
}

QByteArray DocxPackage::documentRelsXml() {
    return QByteArrayLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" "
        "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" "
        "Target=\"styles.xml\"/>"
        "</Relationships>");
}

QByteArray DocxPackage::stylesXml() {
    const QString xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
        "<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Arial\" w:hAnsi=\"Arial\"/>"
        "<w:sz w:val=\"20\"/><w:szCs w:val=\"20\"/></w:rPr></w:rPrDefault></w:docDefaults>"
        "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\">"
        "<w:name w:val=\"Normal\"/></w:style>"
        "<w:style w:type=\"table\" w:styleId=\"TableGrid\"><w:name w:val=\"Table Grid\"/>"
        "<w:tblPr>" +
        tableBordersXml() +
        "</w:tblPr></w:style>"
        "</w:styles>";
    return xml.toUtf8();
}
