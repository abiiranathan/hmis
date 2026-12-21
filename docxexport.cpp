#include "docxexport.hpp"

#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QList>
#include <QLocale>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <array>
#include <functional>

#include "antenatalreport.hpp"
#include "mchreport.hpp"
#include "reportengine.hpp"

namespace {

QString xmlEscape(QString text) {
    text.replace('&', "&amp;");
    text.replace('<', "&lt;");
    text.replace('>', "&gt;");
    text.replace('"', "&quot;");
    text.replace('\'', "&apos;");
    return text;
}

QString runXml(const QString& text, bool bold = false, bool underline = false, int halfPoints = 20,
               bool superscript = false) {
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

    QStringList pieces = text.split('\n');
    QString runs;
    for (int i = 0; i < pieces.size(); ++i) {
        if (i > 0) {
            runs += QString("<w:r>%1<w:br/></w:r>").arg(rPr);
        }
        runs += QString("<w:r>%1<w:t xml:space=\"preserve\">%2</w:t></w:r>")
                    .arg(rPr, xmlEscape(pieces[i]));
    }
    return runs;
}

QString paragraphXml(const QString& text, bool center = false, bool bold = false,
                     bool underline = false, int halfPoints = 20, bool superscript = false,
                     int spacingAfter = 120) {
    QString pPr = "<w:pPr>";
    if (center) {
        pPr += "<w:jc w:val=\"center\"/>";
    }
    pPr += QString(R"(<w:spacing w:after="%1" w:line="240" w:lineRule="auto"/>)").arg(spacingAfter);
    pPr += "</w:pPr>";
    return QString("<w:p>%1%2</w:p>")
        .arg(pPr, runXml(text, bold, underline, halfPoints, superscript));
}

QString emptyParagraphXml() { return paragraphXml("", false, false, false, 20, false, 0); }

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

QString cellXml(const QString& text, int widthTwips, int gridSpan = 1, bool center = false,
                bool bold = false, int halfPoints = 20, bool shadeHeader = false,
                const QString& vMerge = QString()) {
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

QString tableXml(const QVector<int>& widths, const QString& rowsXml) {
    QString grid;
    int totalWidth = 0;
    for (const int width : widths) {
        totalWidth += width;
        grid += QString("<w:gridCol w:w=\"%1\"/>").arg(width);
    }

    return QString(
               "<w:tbl><w:tblPr><w:tblStyle w:val=\"TableGrid\"/>"
               "<w:tblW w:w=\"%1\" w:type=\"dxa\"/><w:tblInd w:w=\"0\" w:type=\"dxa\"/>"
               "%2</w:tblPr><w:tblGrid>%3</w:tblGrid>%4</w:tbl>")
        .arg(totalWidth)
        .arg(tableBordersXml(), grid, rowsXml);
}

QString paddedCount(int value) { return QString("%1").arg(value, 2, 10, QChar('0')); }

QString wrapDocumentXml(const QString& body, bool landscape) {
    QString sectPr;
    if (landscape) {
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
           body + sectPr + "</w:body></w:document>";
}

QString numberText(int value) {
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(value);
}

QString percentText(int numerator, int denominator) {
    if (denominator == 0) {
        return "0.0%";
    }
    return QString::number(100.0 * numerator / denominator, 'f', 1) + "%";
}

QString monthNameText(int month) {
    return QLocale(QLocale::English).monthName(month, QLocale::LongFormat);
}

QString shortMonthNameText(int month) {
    return QLocale(QLocale::English).monthName(month, QLocale::ShortFormat);
}

QString attendanceSectionXml(const ConsultationReportData& report) {
    QString body;
    body += paragraphXml("ATTENDANCE", false, true, false, 28, false, 120);

    const QVector<int> attendanceWidths = {2800, 900, 850, 950, 800, 850, 900, 1000};
    const QVector<int> attendanceNumericWidths = {900, 850, 950, 800, 850, 900, 1000};
    int attendanceNumericWidth = 0;
    for (const int width : attendanceNumericWidths) {
        attendanceNumericWidth += width;
    }

    QString attendanceRows;
    attendanceRows +=
        "<w:tr>" + cellXml("PARTICULARS", attendanceWidths[0], 1, true, true, 20, true, "restart") +
        cellXml("NUMBERS", attendanceNumericWidth, 7, true, true, 20, true) + "</w:tr>";

    const QStringList labels = ConsultationReportData::ageGroupLabels();
    attendanceRows += "<w:tr>" +
                      cellXml("", attendanceWidths[0], 1, true, true, 20, true, "continue") +
                      cellXml("TOTAL", attendanceWidths[1], 1, true, true, 16, true);
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        attendanceRows += cellXml(labels[age], attendanceWidths[2 + age], 1, true, true, 14, true);
    }
    attendanceRows += "</w:tr>";

    attendanceRows +=
        "<w:tr>" + cellXml("TOTAL ATTENDANCE", attendanceWidths[0], 1, false, true, 20) +
        cellXml(numberText(report.attendance.total), attendanceNumericWidth, 7, true, true, 20) +
        "</w:tr>";

    const auto appendAttendanceSexRow = [&](const QString& sex, int total, std::size_t sexIndex) {
        attendanceRows += "<w:tr>" + cellXml(sex, attendanceWidths[0], 1, false, true, 20) +
                          cellXml(numberText(total), attendanceWidths[1], 1, true, true, 20);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            attendanceRows += cellXml(
                paddedCount(
                    report.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]),
                attendanceWidths[2 + age], 1, true, false, 18);
        }
        attendanceRows += "</w:tr>";
    };
    appendAttendanceSexRow("MALE", report.attendance.bySex.maleTotal(), 0);
    appendAttendanceSexRow("FEMALE", report.attendance.bySex.femaleTotal(), 1);

    body += tableXml(attendanceWidths, attendanceRows);
    body += emptyParagraphXml();
    return body;
}

QString selectedCasesSectionXml(const ConsultationReportData& report) {
    QString body;
    body += paragraphXml("TOTAL NUMBER OF SELECTED CASES", false, true, false, 28, false, 120);

    const QVector<int> selectedWidths = {6452, 2898};
    QString selectedRows;
    selectedRows += "<w:tr>" + cellXml("", selectedWidths[0], 1, true, true, 20, true) +
                    cellXml("NUMBER REGISTERED", selectedWidths[1], 1, true, true, 20, true) +
                    "</w:tr>";
    for (const SelectedCaseRow& row : report.selectedCases) {
        selectedRows += "<w:tr>" + cellXml(row.label, selectedWidths[0], 1, false, false, 18) +
                        cellXml(paddedCount(row.count), selectedWidths[1], 1, false, false, 18) +
                        "</w:tr>";
    }
    body += tableXml(selectedWidths, selectedRows);
    body += emptyParagraphXml();
    return body;
}

QString ailmentsSectionXml(const ConsultationReportData& report) {
    QString body;
    body += paragraphXml("AILMENTS/ CASES DIAGNOSED", false, true, false, 28, false, 120);

    const QVector<int> ailmentWidths = {440, 1484, 586, 586, 586, 586, 586,
                                        474, 698,  586, 586, 586, 586, 587};
    const QStringList shortLabels = ConsultationReportData::ageGroupShortLabels();
    QString ailmentRows;

    QString headerTop = "<w:tr>" + cellXml("", ailmentWidths[0], 1, true, true, 16, true) +
                        cellXml("AILMENT", ailmentWidths[1], 1, true, true, 16, true);
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int width = ailmentWidths[2 + (age * 2)] + ailmentWidths[3 + (age * 2)];
        headerTop += cellXml(shortLabels[age], width, 2, true, true, 14, true);
    }
    headerTop += "</w:tr>";
    ailmentRows += headerTop;

    QString headerSub = "<w:tr>" + cellXml("", ailmentWidths[0], 1, true, true, 16, true) +
                        cellXml("", ailmentWidths[1], 1, true, true, 16, true);
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        headerSub += cellXml("M", ailmentWidths[2 + (age * 2)], 1, true, true, 14, true);
        headerSub += cellXml("F", ailmentWidths[3 + (age * 2)], 1, true, true, 14, true);
    }
    headerSub += "</w:tr>";
    ailmentRows += headerSub;

    for (int rowIndex = 0; rowIndex < report.ailments.size(); ++rowIndex) {
        const AilmentRow& row = report.ailments[rowIndex];
        QString rowXml =
            "<w:tr>" + cellXml(QString::number(rowIndex + 1), ailmentWidths[0], 1, true, true, 16) +
            cellXml(row.label, ailmentWidths[1], 1, false, true, 16);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rowXml += cellXml(paddedCount(row.counts.counts[static_cast<std::size_t>(age)][0]),
                              ailmentWidths[2 + (age * 2)], 1, true, false, 14);
            rowXml += cellXml(paddedCount(row.counts.counts[static_cast<std::size_t>(age)][1]),
                              ailmentWidths[3 + (age * 2)], 1, true, false, 14);
        }
        rowXml += "</w:tr>";
        ailmentRows += rowXml;
    }
    body += tableXml(ailmentWidths, ailmentRows);
    return body;
}

QString referralsTableXml(const ReferralReport& referrals) {
    const QVector<int> widths = {2600, 800, 800, 800, 700, 700, 700, 700, 700, 700};
    const QStringList labels = ConsultationReportData::ageGroupLabels();
    QString rows;
    rows += "<w:tr>" + cellXml("REFERRED TO", widths[0], 1, true, true, 16, true) +
            cellXml("TOTAL", widths[1], 1, true, true, 16, true) +
            cellXml("MALE", widths[2], 1, true, true, 16, true) +
            cellXml("FEMALE", widths[3], 1, true, true, 16, true);
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        rows += cellXml(labels[age], widths[4 + age], 1, true, true, 12, true);
    }
    rows += "</w:tr>";

    if (referrals.byDestination.isEmpty()) {
        int totalWidth = 0;
        for (const int width : widths) {
            totalWidth += width;
        }
        rows += "<w:tr>" +
                cellXml("No referrals recorded for this period.", totalWidth, 10, true, false, 16) +
                "</w:tr>";
    } else {
        for (const ReferralDestinationRow& row : referrals.byDestination) {
            rows += "<w:tr>" + cellXml(row.destination, widths[0], 1, false, false, 14) +
                    cellXml(numberText(row.counts.total()), widths[1], 1, true, false, 14) +
                    cellXml(numberText(row.counts.maleTotal()), widths[2], 1, true, false, 14) +
                    cellXml(numberText(row.counts.femaleTotal()), widths[3], 1, true, false, 14);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int value = row.counts.counts[static_cast<std::size_t>(age)][0] +
                                  row.counts.counts[static_cast<std::size_t>(age)][1];
                rows += cellXml(paddedCount(value), widths[4 + age], 1, true, false, 14);
            }
            rows += "</w:tr>";
        }
    }

    rows += "<w:tr>" + cellXml("TOTAL", widths[0], 1, false, true, 16) +
            cellXml(numberText(referrals.total()), widths[1], 1, true, true, 16) +
            cellXml(numberText(referrals.maleTotal()), widths[2], 1, true, true, 16) +
            cellXml(numberText(referrals.femaleTotal()), widths[3], 1, true, true, 16);
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int value = referrals.counts.counts[static_cast<std::size_t>(age)][0] +
                          referrals.counts.counts[static_cast<std::size_t>(age)][1];
        rows += cellXml(paddedCount(value), widths[4 + age], 1, true, true, 14);
    }
    rows += "</w:tr>";
    return tableXml(widths, rows);
}

QString referralsSectionXml(const ReferralReport& referrals) {
    QString body;
    body += paragraphXml("REFERRALS", false, true, false, 28, false, 120);
    body += referralsTableXml(referrals);
    body += emptyParagraphXml();
    return body;
}

QString buildDocumentXml(const ConsultationReportData& report) {
    QString body;

    body += paragraphXml("CONSULTATION DEPARTMENT", true, true, true, 28, false, 0);
    body += paragraphXml("REPORT FOR THE MONTH ENDING " + report.periodEndingText(), true, true,
                         true, 28, false, 240);
    body += attendanceSectionXml(report);
    body += referralsSectionXml(report.referrals);
    body += selectedCasesSectionXml(report);
    body += ailmentsSectionXml(report);

    return wrapDocumentXml(body, false);
}

QString buildBiannualDocumentXml(const PeriodReportData& report) {
    QString body;
    body += paragraphXml("CONSULTATION DEPARTMENT", true, true, true, 28, false, 0);
    body += paragraphXml(report.reportTitle(), true, true, true, 28, false, 120);
    body += paragraphXml(report.periodLabel(), true, false, false, 22, false, 240);
    body += attendanceSectionXml(report.aggregate);
    body += referralsSectionXml(report.aggregate.referrals);
    body += selectedCasesSectionXml(report.aggregate);
    body += ailmentsSectionXml(report.aggregate);
    return wrapDocumentXml(body, false);
}

QString buildAnnualDocumentXml(const PeriodReportData& report) {
    const ConsultationReportData& agg = report.aggregate;
    const int monthCount = report.monthCount();
    const int allAilments = [&] {
        int total = 0;
        for (const AilmentRow& row : agg.ailments) {
            total += row.counts.total();
        }
        return total;
    }();
    const QStringList ageLabels = ConsultationReportData::ageGroupLabels();
    const QStringList ailmentLabels = {"Fevers",
                                       "Tested malaria",
                                       "Malaria positive",
                                       "Cough/cold (not pneumonia)",
                                       "Pneumonia",
                                       "Screened for TB",
                                       "STIs",
                                       "UTI",
                                       "HTN",
                                       "DM",
                                       "Skin diseases",
                                       "Epilepsy",
                                       "CP",
                                       "Typhoid",
                                       "Dysentery"};
    const QStringList selectedLabels = {"Children 0–5 years served",
                                        "Pneumonia (children 0–5)",
                                        "Diarrhoea (children 0–5)",
                                        "Malnutrition (children 0–5)",
                                        "URTI, not pneumonia (children 0–5)",
                                        "Malaria (children 0–5)",
                                        "Hypertension (adults)",
                                        "Cardiac conditions (adults)",
                                        "Cervical cancer: screened",
                                        "Cervical cancer: diagnosed",
                                        "Cervical cancer: treated",
                                        "Infant deaths (0–28 days)",
                                        "Child deaths (28 days–5 years)",
                                        "Maternal deaths"};

    QString body;
    body += paragraphXml("MEDICAL DEPARTMENT", true, true, true, 28, false, 0);
    body += paragraphXml(report.reportTitle(), true, true, true, 28, false, 120);
    body += paragraphXml(
        report.periodLabel() + "   |   Prepared " + QDate::currentDate().toString("d MMMM yyyy"),
        true, false, false, 20, false, 180);
    body += paragraphXml("This report brings together the " + QString::number(monthCount) +
                             " monthly Consultation Department statistics for " +
                             report.periodLabel() + ".",
                         false, false, false, 20, false, 180);

    int peakMonth = 0;
    int peakCount = -1;
    int lowMonth = 0;
    int lowCount = -1;
    for (const ConsultationReportData& m : report.monthly) {
        if (m.attendance.total > peakCount) {
            peakCount = m.attendance.total;
            peakMonth = m.month;
        }
        if (lowCount < 0 || m.attendance.total < lowCount) {
            lowCount = m.attendance.total;
            lowMonth = m.month;
        }
    }

    body += paragraphXml("The year at a glance", false, true, false, 26, false, 120);
    body += paragraphXml("Attendance. There were " + numberText(agg.attendance.total) +
                             " attendances in " + QString::number(monthCount) + " months, about " +
                             numberText(monthCount > 0 ? agg.attendance.total / monthCount : 0) +
                             " a month, ranging from " + numberText(lowCount < 0 ? 0 : lowCount) +
                             " in " + monthNameText(lowMonth) + " to " +
                             numberText(peakCount < 0 ? 0 : peakCount) + " in " +
                             monthNameText(peakMonth) + ". Female clients made up " +
                             percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total) +
                             " of attendance.",
                         false, false, false, 20, false, 120);

    // 1. Attendance.
    body += paragraphXml("1. Attendance", false, true, false, 28, false, 120);
    body +=
        paragraphXml("Table 1. Monthly attendance by sex and age group, " + report.periodLabel(),
                     false, true, false, 20, false, 100);
    {
        const QVector<int> widths = {1500, 900, 850, 850, 950, 1740, 1740, 1740, 1740, 1740, 1740};
        int tableWidth = 0;
        for (const int width : widths) {
            tableWidth += width;
        }
        QString rows = "<w:tr>" + cellXml("Month", widths[0], 1, true, true, 16, true) +
                       cellXml("Total", widths[1], 1, true, true, 16, true) +
                       cellXml("Male", widths[2], 1, true, true, 16, true) +
                       cellXml("Female", widths[3], 1, true, true, 16, true) +
                       cellXml("Female share", widths[4], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rows += cellXml(ageLabels[age], widths[5 + age], 1, true, true, 14, true);
        }
        rows += "</w:tr>";
        for (const ConsultationReportData& m : report.monthly) {
            rows +=
                "<w:tr>" + cellXml(monthNameText(m.month), widths[0], 1, false, false, 14) +
                cellXml(numberText(m.attendance.total), widths[1], 1, true, false, 14) +
                cellXml(numberText(m.attendance.bySex.maleTotal()), widths[2], 1, true, false, 14) +
                cellXml(numberText(m.attendance.bySex.femaleTotal()), widths[3], 1, true, false,
                        14) +
                cellXml(percentText(m.attendance.bySex.femaleTotal(), m.attendance.total),
                        widths[4], 1, true, false, 14);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int value = m.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                                  m.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
                rows += cellXml(numberText(value), widths[5 + age], 1, true, false, 14);
            }
            rows += "</w:tr>";
        }
        rows +=
            "<w:tr>" + cellXml("Total", widths[0], 1, false, true, 16) +
            cellXml(numberText(agg.attendance.total), widths[1], 1, true, true, 16) +
            cellXml(numberText(agg.attendance.bySex.maleTotal()), widths[2], 1, true, true, 16) +
            cellXml(numberText(agg.attendance.bySex.femaleTotal()), widths[3], 1, true, true, 16) +
            cellXml(percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total),
                    widths[4], 1, true, true, 16);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int value = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                              agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
            rows += cellXml(numberText(value), widths[5 + age], 1, true, true, 16);
        }
        rows += "</w:tr>";
        (void)tableWidth;
        body += tableXml(widths, rows);
    }
    body += paragraphXml(
        "Source: monthly attendance returns. Each month's total equals male plus "
        "female, and also the sum of the six age groups.",
        false, false, false, 16, false, 160);

    body += paragraphXml("1.1 Age and sex profile", false, true, false, 24, false, 100);
    body += paragraphXml("Table 2. Annual attendance by sex and age group, " + report.periodLabel(),
                         false, true, false, 20, false, 100);
    {
        const QVector<int> widths = {1400, 1800, 1800, 1800, 1800, 1800, 1800, 1400, 1500};
        QString rows = "<w:tr>" + cellXml("Sex", widths[0], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rows += cellXml(ageLabels[age], widths[1 + age], 1, true, true, 14, true);
        }
        rows += cellXml("Total", widths[7], 1, true, true, 16, true) +
                cellXml("Share of total", widths[8], 1, true, true, 16, true) + "</w:tr>";
        const auto appendSexRow = [&](const QString& sex, std::size_t sexIndex, int total) {
            rows += "<w:tr>" + cellXml(sex, widths[0], 1, false, true, 16);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows += cellXml(
                    numberText(
                        agg.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]),
                    widths[1 + age], 1, true, false, 14);
            }
            rows +=
                cellXml(numberText(total), widths[7], 1, true, false, 14) +
                cellXml(percentText(total, agg.attendance.total), widths[8], 1, true, false, 14) +
                "</w:tr>";
        };
        appendSexRow("Male", 0, agg.attendance.bySex.maleTotal());
        appendSexRow("Female", 1, agg.attendance.bySex.femaleTotal());
        rows += "<w:tr>" + cellXml("Total", widths[0], 1, false, true, 16);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int value = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                              agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
            rows += cellXml(numberText(value), widths[1 + age], 1, true, true, 14);
        }
        rows += cellXml(numberText(agg.attendance.total), widths[7], 1, true, true, 14) +
                cellXml("100.0%", widths[8], 1, true, true, 14) + "</w:tr>";
        rows += "<w:tr>" + cellXml("Female share", widths[0], 1, false, true, 16);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int male = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0];
            const int female = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
            rows +=
                cellXml(percentText(female, male + female), widths[1 + age], 1, true, false, 14);
        }
        rows += cellXml(percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total),
                        widths[7], 1, true, false, 14) +
                cellXml("—", widths[8], 1, true, false, 14) + "</w:tr>";
        body += tableXml(widths, rows);
    }

    // 2. Selected cases.
    body += paragraphXml("2. Selected cases", false, true, false, 28, false, 120);
    body += paragraphXml(
        "The selected-case table tracks 14 indicators: children served, five childhood "
        "conditions, two adult conditions, three cervical cancer indicators and three mortality "
        "indicators.",
        false, false, false, 20, false, 120);
    body +=
        paragraphXml("Table 3. Monthly selected cases and annual totals, " + report.periodLabel(),
                     false, true, false, 20, false, 100);
    {
        const int monthWidth = monthCount > 0 ? std::min(950, 9900 / monthCount) : 0;
        QVector<int> widths;
        widths << 3400;
        for (int i = 0; i < monthCount; ++i) {
            widths << monthWidth;
        }
        widths << 1000 << 1100;
        int tableWidth = 0;
        for (const int width : widths) {
            tableWidth += width;
        }
        QString rows = "<w:tr>" + cellXml("Indicator", widths[0], 1, true, true, 16, true);
        for (const ConsultationReportData& m : report.monthly) {
            rows += cellXml(shortMonthNameText(m.month), widths[1], 1, true, true, 14, true);
        }
        rows += cellXml("Total", widths[widths.size() - 2], 1, true, true, 14, true) +
                cellXml("Monthly average", widths[widths.size() - 1], 1, true, true, 14, true) +
                "</w:tr>";

        const auto appendGroup = [&](const QString& title) {
            rows += "<w:tr>" + cellXml(title, tableWidth, monthCount + 3, false, true, 16, true) +
                    "</w:tr>";
        };
        const auto appendSelectedRow = [&](int index) {
            int total = 0;
            rows += "<w:tr>" + cellXml(index >= 0 && index < selectedLabels.size()
                                           ? selectedLabels[index]
                                           : QString(),
                                       widths[0], 1, false, false, 14);
            for (int mIndex = 0; mIndex < report.monthly.size(); ++mIndex) {
                const ConsultationReportData& m = report.monthly[mIndex];
                const int value =
                    index >= 0 && index < m.selectedCases.size() ? m.selectedCases[index].count : 0;
                total += value;
                rows += cellXml(numberText(value), widths[1 + mIndex], 1, true, false, 14);
            }
            const double average = monthCount > 0 ? static_cast<double>(total) / monthCount : 0.0;
            rows += cellXml(numberText(total), widths[widths.size() - 2], 1, true, true, 14) +
                    cellXml(QString::number(average, 'f', 1), widths[widths.size() - 1], 1, true,
                            false, 14) +
                    "</w:tr>";
        };

        appendGroup("CHILD HEALTH (0–5 YEARS)");
        for (int idx = 0; idx <= 5; ++idx) {
            appendSelectedRow(idx);
        }
        {
            int total = 0;
            rows +=
                "<w:tr>" + cellXml("Total, five child conditions", widths[0], 1, false, true, 14);
            for (int mIndex = 0; mIndex < report.monthly.size(); ++mIndex) {
                const ConsultationReportData& m = report.monthly[mIndex];
                int value = 0;
                for (int idx = 1; idx <= 5 && idx < m.selectedCases.size(); ++idx) {
                    value += m.selectedCases[idx].count;
                }
                total += value;
                rows += cellXml(numberText(value), widths[1 + mIndex], 1, true, false, 14);
            }
            const double average = monthCount > 0 ? static_cast<double>(total) / monthCount : 0.0;
            rows += cellXml(numberText(total), widths[widths.size() - 2], 1, true, true, 14) +
                    cellXml(QString::number(average, 'f', 1), widths[widths.size() - 1], 1, true,
                            false, 14) +
                    "</w:tr>";
        }
        appendGroup("ADULT HEALTH");
        appendSelectedRow(6);
        appendSelectedRow(7);
        appendGroup("CERVICAL CANCER");
        appendSelectedRow(8);
        appendSelectedRow(9);
        appendSelectedRow(10);
        appendGroup("MORTALITY");
        appendSelectedRow(11);
        appendSelectedRow(12);
        appendSelectedRow(13);
        body += tableXml(widths, rows);
    }

    // 3. Ailments.
    body += paragraphXml("3. Ailments and cases diagnosed", false, true, false, 28, false, 120);
    body += paragraphXml(
        "The ailment table records 15 line items a month by age group and sex, "
        "giving " +
            numberText(allAilments) + " line items over " + QString::number(monthCount) +
            " months.",
        false, false, false, 20, false, 120);
    body += paragraphXml("3.1 Annual and monthly ailment line items", false, true, false, 24, false,
                         100);
    body += paragraphXml(
        "Table 4. Ailment/case line items by age and sex, and by month, " + report.periodLabel(),
        false, true, false, 20, false, 100);
    {
        const int monthWidth = monthCount > 0 ? (15400 - 1900 - 6000 - 650 - 650) / monthCount : 0;
        QVector<int> widths;
        widths << 1900;
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            widths << 500 << 500;
        }
        widths << 650;
        for (int i = 0; i < monthCount; ++i) {
            widths << monthWidth;
        }
        widths << 650;
        int tableWidth = 0;
        for (const int width : widths) {
            tableWidth += width;
        }
        QString rows = "<w:tr>" + cellXml("Ailment", widths[0], 1, true, true, 14, true, "restart");
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int width = widths[1 + (age * 2)] + widths[2 + (age * 2)];
            rows += cellXml(ageLabels[age], width, 2, true, true, 12, true);
        }
        const int annualCol = 1 + (REPORT_AGE_GROUP_COUNT * 2);
        rows += cellXml("Annual total", widths[annualCol], 1, true, true, 12, true, "restart");
        for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
            rows += cellXml(shortMonthNameText(report.monthly[mIndex].month),
                            widths[annualCol + 1 + mIndex], 1, true, true, 12, true, "restart");
        }
        rows += cellXml("Share", widths[widths.size() - 1], 1, true, true, 12, true, "restart") +
                "</w:tr><w:tr>";
        rows += cellXml("", widths[0], 1, true, true, 12, true, "continue");
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rows += cellXml("M", widths[1 + (age * 2)], 1, true, true, 12, true);
            rows += cellXml("F", widths[2 + (age * 2)], 1, true, true, 12, true);
        }
        rows += cellXml("", widths[annualCol], 1, true, true, 12, true, "continue");
        for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
            rows +=
                cellXml("", widths[annualCol + 1 + mIndex], 1, true, true, 12, true, "continue");
        }
        rows +=
            cellXml("", widths[widths.size() - 1], 1, true, true, 12, true, "continue") + "</w:tr>";

        for (int rowIndex = 0; rowIndex < agg.ailments.size(); ++rowIndex) {
            const AilmentRow& row = agg.ailments[rowIndex];
            rows += "<w:tr>" + cellXml(ailmentLabels[rowIndex], widths[0], 1, false, false, 12);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows += cellXml(numberText(row.counts.counts[static_cast<std::size_t>(age)][0]),
                                widths[1 + (age * 2)], 1, true, false, 12);
                rows += cellXml(numberText(row.counts.counts[static_cast<std::size_t>(age)][1]),
                                widths[2 + (age * 2)], 1, true, false, 12);
            }
            rows += cellXml(numberText(row.counts.total()), widths[annualCol], 1, true, true, 12);
            for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
                const ConsultationReportData& m = report.monthly[mIndex];
                const int value =
                    rowIndex < m.ailments.size() ? m.ailments[rowIndex].counts.total() : 0;
                rows +=
                    cellXml(numberText(value), widths[annualCol + 1 + mIndex], 1, true, false, 12);
            }
            rows += cellXml(percentText(row.counts.total(), allAilments), widths[widths.size() - 1],
                            1, true, false, 12) +
                    "</w:tr>";
        }
        // All ailments row.
        rows += "<w:tr>" + cellXml("All ailments", widths[0], 1, false, true, 12);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            int male = 0;
            int female = 0;
            for (const AilmentRow& row : agg.ailments) {
                male += row.counts.counts[static_cast<std::size_t>(age)][0];
                female += row.counts.counts[static_cast<std::size_t>(age)][1];
            }
            rows += cellXml(numberText(male), widths[1 + (age * 2)], 1, true, true, 12);
            rows += cellXml(numberText(female), widths[2 + (age * 2)], 1, true, true, 12);
        }
        rows += cellXml(numberText(allAilments), widths[annualCol], 1, true, true, 12);
        for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
            int value = 0;
            for (const AilmentRow& row : report.monthly[mIndex].ailments) {
                value += row.counts.total();
            }
            rows += cellXml(numberText(value), widths[annualCol + 1 + mIndex], 1, true, true, 12);
        }
        rows += cellXml("100.0%", widths[widths.size() - 1], 1, true, true, 12) + "</w:tr>";
        (void)tableWidth;
        body += tableXml(widths, rows);
    }

    // 4. Reattendances, referrals and deworming.
    body += paragraphXml("4. Reattendances, referrals and deworming", false, true, false, 28, false,
                         120);
    body += paragraphXml("4.1 Reattendances and referrals", false, true, false, 24, false, 100);
    body += paragraphXml(
        "Table 5. Reported reattendances and referrals by month, age group and "
        "sex, " +
            QString::number(report.year),
        false, true, false, 20, false, 100);
    {
        const int ageWidth = (15400 - 1300 - 1000) / 12;
        QVector<int> widths;
        widths << 1300;
        for (int i = 0; i < 12; ++i) {
            widths << ageWidth;
        }
        widths << 1000;
        int tableWidth = 0;
        for (const int width : widths) {
            tableWidth += width;
        }

        QString rows = "<w:tr>" + cellXml("Month", widths[0], 1, true, true, 14, true, "restart");
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int width = widths[1 + (age * 2)] + widths[2 + (age * 2)];
            rows += cellXml(ageLabels[age], width, 2, true, true, 12, true);
        }
        rows += cellXml("Total", widths[widths.size() - 1], 1, true, true, 14, true, "restart") +
                "</w:tr><w:tr>";
        rows += cellXml("", widths[0], 1, true, true, 14, true, "continue");
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rows += cellXml("M", widths[1 + (age * 2)], 1, true, true, 12, true);
            rows += cellXml("F", widths[2 + (age * 2)], 1, true, true, 12, true);
        }
        rows +=
            cellXml("", widths[widths.size() - 1], 1, true, true, 14, true, "continue") + "</w:tr>";

        const auto appendStatusBlock =
            [&](const QString& title,
                const std::function<const AgeSexMatrix&(const ConsultationReportData&)>& getter) {
                int reported = 0;
                for (const ConsultationReportData& m : report.monthly) {
                    if (getter(m).total() > 0) {
                        reported++;
                    }
                }
                rows += "<w:tr>" +
                        cellXml(title + " (" + QString::number(reported) + " of " +
                                    QString::number(monthCount) + " months reported)",
                                tableWidth, 14, false, true, 16, true) +
                        "</w:tr>";
                for (const ConsultationReportData& m : report.monthly) {
                    const AgeSexMatrix& matrix = getter(m);
                    if (matrix.total() == 0) {
                        continue;
                    }
                    rows +=
                        "<w:tr>" + cellXml(monthNameText(m.month), widths[0], 1, false, false, 14);
                    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                        rows += cellXml(numberText(matrix.counts[static_cast<std::size_t>(age)][0]),
                                        widths[1 + (age * 2)], 1, true, false, 12);
                        rows += cellXml(numberText(matrix.counts[static_cast<std::size_t>(age)][1]),
                                        widths[2 + (age * 2)], 1, true, false, 12);
                    }
                    rows += cellXml(numberText(matrix.total()), widths[widths.size() - 1], 1, true,
                                    true, 12) +
                            "</w:tr>";
                }
                const AgeSexMatrix& totalMatrix = getter(agg);
                rows += "<w:tr>" + cellXml("Reported total", widths[0], 1, false, true, 14);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    rows +=
                        cellXml(numberText(totalMatrix.counts[static_cast<std::size_t>(age)][0]),
                                widths[1 + (age * 2)], 1, true, true, 12);
                    rows +=
                        cellXml(numberText(totalMatrix.counts[static_cast<std::size_t>(age)][1]),
                                widths[2 + (age * 2)], 1, true, true, 12);
                }
                rows += cellXml(numberText(totalMatrix.total()), widths[widths.size() - 1], 1, true,
                                true, 12) +
                        "</w:tr>";
            };
        appendStatusBlock("REATTENDANCES",
                          [](const ConsultationReportData& data) -> const AgeSexMatrix& {
                              return data.reattendances;
                          });
        appendStatusBlock("REFERRALS",
                          [](const ConsultationReportData& data) -> const AgeSexMatrix& {
                              return data.referrals.counts;
                          });
        body += tableXml(widths, rows);
    }

    body += paragraphXml("Referrals by destination, " + report.periodLabel(), false, true, false,
                         20, false, 100);
    body += referralsTableXml(agg.referrals);

    body += paragraphXml("4.2 Deworming", false, true, false, 24, false, 100);
    body += paragraphXml("Deworming activity is not recorded in the HMIS database.", false, false,
                         false, 18, false, 120);

    return wrapDocumentXml(body, true);
}

QString contentTypesXml() {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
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
           "</Types>";
}

QString rootRelsXml() {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
           "<Relationship Id=\"rId1\" "
           "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/"
           "officeDocument\" "
           "Target=\"word/document.xml\"/>"
           "</Relationships>";
}

QString documentRelsXml() {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
           "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
           "<Relationship Id=\"rId1\" "
           "Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" "
           "Target=\"styles.xml\"/>"
           "</Relationships>";
}

QString stylesXml() {
    return "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>"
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
}

quint32 crc32(const QByteArray& data) {
    static std::array<quint32, 256> table{};
    static bool initialized = false;
    if (!initialized) {
        for (quint32 i = 0; i < 256; ++i) {
            quint32 value = i;
            for (int bit = 0; bit < 8; ++bit) {
                value = (value & 1U) != 0U ? 0xEDB88320U ^ (value >> 1U) : value >> 1U;
            }
            table[i] = value;
        }
        initialized = true;
    }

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

struct ZipEntry {
    QByteArray name;
    QByteArray data;
};

bool writeStoredZip(const QString& filePath, const QList<ZipEntry>& entries,
                    QString* errorMessage) {
    QByteArray output;
    QByteArray centralDirectory;

    for (const ZipEntry& entry : entries) {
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

QString buildAntenatalDocumentXml(const AntenatalReportData& report) {
    QString body;
    body += paragraphXml("ANTENATAL CARE REPORT", true, true, true, 28, false, 0);
    body += paragraphXml("Reporting month: " + report.periodLabel(), true, false, false, 22, false,
                         240);
    body += paragraphXml("ANC Indicators", false, true, false, 24, false, 120);

    const QVector<int> indicatorWidths = {11500, 4000};
    QString indicatorRows =
        "<w:tr>" + cellXml("INDICATOR", indicatorWidths[0], 1, false, true, 18, true) +
        cellXml("COUNT", indicatorWidths[1], 1, true, true, 18, true) + "</w:tr>";
    for (const AntenatalIndicator& indicator : antenatalIndicators(report)) {
        indicatorRows +=
            "<w:tr>" + cellXml(indicator.label, indicatorWidths[0], 1, false, false, 18) +
            cellXml(numberText(indicator.count), indicatorWidths[1], 1, true, false, 18) +
            "</w:tr>";
    }
    body += tableXml(indicatorWidths, indicatorRows);
    body += emptyParagraphXml();

    body +=
        paragraphXml("ANC Register — " + report.periodLabel(), false, true, false, 24, false, 120);
    const QVector<int> recordWidths = {1000, 900,  1000, 900,  1200, 1100,
                                       900,  1000, 1000, 1200, 1200, 4100};
    int totalRecordWidth = 0;
    for (const int width : recordWidths) {
        totalRecordWidth += width;
    }

    QString recordRows = "<w:tr>" + cellXml("DATE", recordWidths[0], 1, true, true, 14, true) +
                         cellXml("SERIAL", recordWidths[1], 1, true, true, 14, true) +
                         cellXml("CLIENT NO", recordWidths[2], 1, true, true, 14, true) +
                         cellXml("ANC VISIT", recordWidths[3], 1, true, true, 14, true) +
                         cellXml("REFERRAL", recordWidths[4], 1, true, true, 14, true) +
                         cellXml("IPT DOSE", recordWidths[5], 1, true, true, 14, true) +
                         cellXml("IRON", recordWidths[6], 1, true, true, 14, true) +
                         cellXml("FOLIC ACID", recordWidths[7], 1, true, true, 14, true) +
                         cellXml("FREE LLIN", recordWidths[8], 1, true, true, 14, true) +
                         cellXml("SYPHILIS", recordWidths[9], 1, true, true, 14, true) +
                         cellXml("PMTCT", recordWidths[10], 1, true, true, 14, true) +
                         cellXml("ART REGIMEN", recordWidths[11], 1, true, true, 14, true) +
                         "</w:tr>";

    if (report.records.isEmpty()) {
        recordRows += "<w:tr>" +
                      cellXml("No antenatal care records were recorded for this month.",
                              totalRecordWidth, 12, true, false, 16) +
                      "</w:tr>";
    } else {
        for (const AntenatalVisit& visit : report.records) {
            recordRows += "<w:tr>" +
                          cellXml(visit.dateRecorded, recordWidths[0], 1, true, false, 12) +
                          cellXml(visit.serialNo, recordWidths[1], 1, true, false, 12) +
                          cellXml(visit.clientNo, recordWidths[2], 1, true, false, 12) +
                          cellXml(visit.ancVisit, recordWidths[3], 1, true, false, 12) +
                          cellXml(visit.referralStatus, recordWidths[4], 1, true, false, 12) +
                          cellXml(visit.iptDose, recordWidths[5], 1, true, false, 12) +
                          cellXml(visit.iron, recordWidths[6], 1, true, false, 12) +
                          cellXml(visit.folicAcid, recordWidths[7], 1, true, false, 12) +
                          cellXml(visit.freeLlin, recordWidths[8], 1, true, false, 12) +
                          cellXml(visit.syphilis, recordWidths[9], 1, true, false, 12) +
                          cellXml(visit.pmtctCode, recordWidths[10], 1, true, false, 12) +
                          cellXml(visit.art, recordWidths[11], 1, false, false, 12) + "</w:tr>";
        }
    }
    body += tableXml(recordWidths, recordRows);
    return wrapDocumentXml(body, true);
}

QString multilineParagraphsXml(const QString& text, int halfPoints = 20) {
    QString body;
    const QStringList lines = text.split('\n');
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            body += paragraphXml(trimmed, false, false, false, halfPoints, false, 80);
        }
    }
    return body;
}

QString buildMchDocumentXml(const MchReportData& report) {
    QString body;
    body += paragraphXml("MIDWIFERY DEPARTMENT REPORT FOR THE MONTH OF " +
                             report.periodLabel().toUpper() + ".",
                         true, true, true, 26, false, 160);
    body += paragraphXml(mchIntroText(report), false, false, false, 20, false, 160);

    body += paragraphXml("FAMILY PLANNING UNIT.", false, true, true, 22, false, 80);
    body += paragraphXml(mchFamilyPlanningNarrative(report), false, false, false, 20, false, 120);

    const QVector<int> twoColumnWidths = {11000, 4500};
    const auto buildTwoColumnRows = [&](const QString& headerLeft,
                                        const QList<MchLabeledCount>& rows, bool highlightTotal) {
        QString tableRows =
            "<w:tr>" + cellXml(headerLeft, twoColumnWidths[0], 1, true, true, 16, true) +
            cellXml("NUMBER REGISTERED", twoColumnWidths[1], 1, true, true, 16, true) + "</w:tr>";
        for (const MchLabeledCount& row : rows) {
            const bool bold = highlightTotal &&
                              row.label == QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED");
            tableRows +=
                "<w:tr>" + cellXml(row.label, twoColumnWidths[0], 1, false, bold, 16) +
                cellXml(paddedCount(row.count), twoColumnWidths[1], 1, true, bold, 16) + "</w:tr>";
        }
        return tableRows;
    };

    body += tableXml(twoColumnWidths, buildTwoColumnRows(
                                          QStringLiteral("FAMILY PLANNING SERVICE"),
                                          mchFamilyPlanningRows(report), true));
    body += emptyParagraphXml();

    body += paragraphXml("ANTENATAL CARE", false, true, true, 22, false, 80);
    body += paragraphXml(mchAntenatalNarrative(report), false, false, false, 20, false, 120);
    body += tableXml(twoColumnWidths, buildTwoColumnRows(QStringLiteral("ANTENATAL SERVICE"),
                                                          mchAntenatalRows(report), true));
    body += emptyParagraphXml();

    body += paragraphXml("MATERNITY AND DELIVERIES.", false, true, true, 22, false, 80);
    body += paragraphXml(mchMaternitySummary(report), false, false, false, 20, false, 120);
    body += multilineParagraphsXml(report.maternity.cases);

    body += paragraphXml("ANC, F.P and MATERNITY ATTENDANCE", false, true, true, 22, false, 80);
    const QStringList ageLabels = mchAgeGroupLabels();
    const QVector<int> ageTableWidths = {3200, 2000, 2000, 2000, 2000, 2000, 2000};
    QString ageRows = "<w:tr>" + cellXml("AGE RANGE", ageTableWidths[0], 1, true, true, 16, true);
    for (int i = 0; i < ageLabels.size(); ++i) {
        ageRows += cellXml(ageLabels.at(i), ageTableWidths[1 + i], 1, true, true, 14, true);
    }
    ageRows += cellXml("TOTAL", ageTableWidths[6], 1, true, true, 16, true) + "</w:tr>";

    const auto appendAgeRow = [&](const QString& label, const MchAgeCounts& counts) {
        ageRows += "<w:tr>" + cellXml(label, ageTableWidths[0], 1, false, false, 16);
        int total = 0;
        for (int i = 0; i < kMchAgeGroupCount; ++i) {
            const int count = counts[static_cast<std::size_t>(i)];
            total += count;
            ageRows += cellXml(paddedCount(count), ageTableWidths[1 + i], 1, true, false, 16);
        }
        ageRows += cellXml(paddedCount(total), ageTableWidths[6], 1, true, true, 16) + "</w:tr>";
    };
    appendAgeRow(QStringLiteral("Family planning clients"), report.familyPlanning.clientsByAge);
    appendAgeRow(QStringLiteral("Antenatal mothers"), report.anc.mothersByAge);
    appendAgeRow(QStringLiteral("Mothers who delivered"), report.maternity.deliveredByAge);
    body += tableXml(ageTableWidths, ageRows);
    body += emptyParagraphXml();

    body += paragraphXml("MATERNITY SERVICES", false, true, true, 22, false, 80);
    QString maternityRows =
        "<w:tr>" + cellXml("MATERNITY SERVICES", twoColumnWidths[0], 1, true, true, 16, true) +
        cellXml("NUMBER REGISTERED", twoColumnWidths[1], 1, true, true, 16, true) + "</w:tr>";
    for (const MchLabeledCount& row : mchMaternityServiceRows(report)) {
        maternityRows +=
            "<w:tr>" + cellXml(row.label, twoColumnWidths[0], 1, false, false, 16) +
            cellXml(paddedCount(row.count), twoColumnWidths[1], 1, true, false, 16) + "</w:tr>";
    }
    body += tableXml(twoColumnWidths, maternityRows);
    body += emptyParagraphXml();

    body += paragraphXml("YOUNG CHILD CLINIC (YCC)", false, true, true, 22, false, 80);
    body += paragraphXml(mchYccNarrative(report), false, false, false, 20, false, 120);

    const QStringList yccLabels = mchYccAgeGroupLabels();
    body += paragraphXml("YCC Attendance", false, true, false, 20, false, 60);

    QVector<int> attendanceWidths;
    attendanceWidths << 1800;
    for (int i = 0; i < 14; ++i) {
        attendanceWidths << 860;
    }
    attendanceWidths << 1500;

    QString attendanceRows;
    attendanceRows += "<w:tr>" +
                      cellXml("AGE RANGE", attendanceWidths[0], 1, true, true, 13, true, "restart");
    for (int i = 0; i < kYccAgeGroupCount; ++i) {
        attendanceRows +=
            cellXml(yccLabels.at(i), attendanceWidths[1 + (i * 2)] * 2, 2, true, true, 12, true);
    }
    attendanceRows +=
        cellXml("TOTAL", attendanceWidths[15], 1, true, true, 13, true, "restart") + "</w:tr>";

    attendanceRows += "<w:tr>" +
                      cellXml("", attendanceWidths[0], 1, true, true, 12, true, "continue");
    for (int i = 0; i < kYccAgeGroupCount; ++i) {
        attendanceRows += cellXml("M", attendanceWidths[1 + (i * 2)], 1, true, true, 12, true) +
                          cellXml("F", attendanceWidths[2 + (i * 2)], 1, true, true, 12, true);
    }
    attendanceRows +=
        cellXml("", attendanceWidths[15], 1, true, true, 12, true, "continue") + "</w:tr>";

    int attendanceGrandTotal = 0;
    attendanceRows += "<w:tr>" + cellXml("NUMBER", attendanceWidths[0], 1, true, false, 13);
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        const MchSexCount& count = report.yccAttendance[static_cast<std::size_t>(age)];
        attendanceGrandTotal += count.total();
        attendanceRows +=
            cellXml(paddedCount(count.male), attendanceWidths[1 + (age * 2)], 1, true, false, 12) +
            cellXml(paddedCount(count.female), attendanceWidths[2 + (age * 2)], 1, true, false,
                    12);
    }
    attendanceRows += cellXml(paddedCount(attendanceGrandTotal), attendanceWidths[15], 1, true,
                              true, 13) +
                      "</w:tr>";
    body += tableXml(attendanceWidths, attendanceRows);
    body += emptyParagraphXml();

    body += paragraphXml("Immunization", false, true, false, 20, false, 60);
    const QStringList antigenLabels = mchImmunizationAntigenLabels();
    QVector<int> immunizationWidths;
    immunizationWidths << 1700;
    for (int i = 0; i < 12; ++i) {
        immunizationWidths << 1000;
    }
    immunizationWidths << 1300;

    QString immunizationRows;
    immunizationRows += "<w:tr>" +
                        cellXml("AGE RANGE", immunizationWidths[0], 1, true, true, 12, true,
                                "restart");
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        immunizationRows += cellXml(antigenLabels.at(antigen),
                                    immunizationWidths[1 + (antigen * 2)] * 2, 2, true, true, 10,
                                    true);
    }
    immunizationRows +=
        cellXml("TOTAL", immunizationWidths[13], 1, true, true, 12, true, "restart") + "</w:tr>";

    immunizationRows += "<w:tr>" +
                        cellXml("", immunizationWidths[0], 1, true, true, 10, true, "continue");
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        immunizationRows +=
            cellXml("M", immunizationWidths[1 + (antigen * 2)], 1, true, true, 10, true) +
            cellXml("F", immunizationWidths[2 + (antigen * 2)], 1, true, true, 10, true);
    }
    immunizationRows +=
        cellXml("", immunizationWidths[13], 1, true, true, 10, true, "continue") + "</w:tr>";

    std::array<int, kMchAntigenCount> columnMale{};
    std::array<int, kMchAntigenCount> columnFemale{};
    int immunizationGrandTotal = 0;
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        immunizationRows += "<w:tr>" +
                            cellXml(yccLabels.at(age), immunizationWidths[0], 1, false, false, 12);
        int rowTotal = 0;
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            const MchSexCount& count =
                report.immunization[static_cast<std::size_t>(age)][static_cast<std::size_t>(
                    antigen)];
            columnMale[static_cast<std::size_t>(antigen)] += count.male;
            columnFemale[static_cast<std::size_t>(antigen)] += count.female;
            rowTotal += count.total();
            immunizationRows +=
                cellXml(paddedCount(count.male), immunizationWidths[1 + (antigen * 2)], 1, true,
                        false, 11) +
                cellXml(paddedCount(count.female), immunizationWidths[2 + (antigen * 2)], 1, true,
                        false, 11);
        }
        immunizationGrandTotal += rowTotal;
        immunizationRows +=
            cellXml(paddedCount(rowTotal), immunizationWidths[13], 1, true, true, 11) + "</w:tr>";
    }

    immunizationRows += "<w:tr>" + cellXml("TOTAL", immunizationWidths[0], 1, true, true, 12);
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        immunizationRows +=
            cellXml(paddedCount(columnMale[static_cast<std::size_t>(antigen)]),
                    immunizationWidths[1 + (antigen * 2)], 1, true, true, 11) +
            cellXml(paddedCount(columnFemale[static_cast<std::size_t>(antigen)]),
                    immunizationWidths[2 + (antigen * 2)], 1, true, true, 11);
    }
    immunizationRows +=
        cellXml(paddedCount(immunizationGrandTotal), immunizationWidths[13], 1, true, true, 11) +
        "</w:tr>";
    body += tableXml(immunizationWidths, immunizationRows);
    body += emptyParagraphXml();

    const QVector<int> screeningWidths = {6500, 3000, 3000, 3000};
    QString screeningRows =
        "<w:tr>" + cellXml("", screeningWidths[0], 1, true, true, 16, true) +
        cellXml("Static", screeningWidths[1], 1, true, true, 16, true) +
        cellXml("Outreach", screeningWidths[2], 1, true, true, 16, true) +
        cellXml("Tested positive (at both)", screeningWidths[3], 1, true, true, 16, true) +
        "</w:tr>";
    const auto appendScreeningRow = [&](const QString& label, const MchScreeningRow& row) {
        screeningRows +=
            "<w:tr>" + cellXml(label, screeningWidths[0], 1, false, false, 15) +
            cellXml(paddedCount(row.stat), screeningWidths[1], 1, true, false, 15) +
            cellXml(paddedCount(row.outreach), screeningWidths[2], 1, true, false, 15) +
            cellXml(paddedCount(row.positive), screeningWidths[3], 1, true, false, 15) +
            "</w:tr>";
    };
    appendScreeningRow(QStringLiteral("No. of expectant mothers screened for Malaria"),
                       report.screening.malaria);
    appendScreeningRow(QStringLiteral("No. of expectant mothers screened for U.T.I"),
                       report.screening.uti);
    appendScreeningRow(QStringLiteral("No. of expectant mothers screened for H.I.V"),
                       report.screening.hiv);
    appendScreeningRow(QStringLiteral("No. of expectant mothers screened for Anaemia"),
                       report.screening.anaemia);
    appendScreeningRow(QStringLiteral("No. of HIV Positive newborns in the reporting period"),
                       report.screening.hivPositiveNewborns);
    body += tableXml(screeningWidths, screeningRows);
    body += emptyParagraphXml();

    body += paragraphXml("HOME VISIT", false, true, true, 22, false, 80);
    body += multilineParagraphsXml(report.narratives.homeVisit);

    body += paragraphXml("Special thanks", false, true, false, 22, false, 80);
    body += multilineParagraphsXml(report.narratives.closingRemarks);
    body += paragraphXml("MCH DEPARTMENT", true, true, false, 20, false, 0);

    return wrapDocumentXml(body, true);
}

}  // namespace

bool exportConsultationReportToDocx(const QString& filePath, const ConsultationReportData& report,
                                    QString* errorMessage) {
    const QList<ZipEntry> entries = {
        ZipEntry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml().toUtf8()},
        ZipEntry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/document.xml"),
                 .data = buildDocumentXml(report).toUtf8()},
        ZipEntry{.name = QByteArray("word/_rels/document.xml.rels"),
                 .data = documentRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/styles.xml"), .data = stylesXml().toUtf8()},
    };
    return writeStoredZip(filePath, entries, errorMessage);
}

bool exportBiannualReportToDocx(const QString& filePath, const PeriodReportData& report,
                                QString* errorMessage) {
    const QList<ZipEntry> entries = {
        ZipEntry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml().toUtf8()},
        ZipEntry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/document.xml"),
                 .data = buildBiannualDocumentXml(report).toUtf8()},
        ZipEntry{.name = QByteArray("word/_rels/document.xml.rels"),
                 .data = documentRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/styles.xml"), .data = stylesXml().toUtf8()},
    };
    return writeStoredZip(filePath, entries, errorMessage);
}

bool exportAnnualReportToDocx(const QString& filePath, const PeriodReportData& report,
                              QString* errorMessage) {
    const QList<ZipEntry> entries = {
        ZipEntry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml().toUtf8()},
        ZipEntry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/document.xml"),
                 .data = buildAnnualDocumentXml(report).toUtf8()},
        ZipEntry{.name = QByteArray("word/_rels/document.xml.rels"),
                 .data = documentRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/styles.xml"), .data = stylesXml().toUtf8()},
    };
    return writeStoredZip(filePath, entries, errorMessage);
}

bool exportAntenatalReportToDocx(const QString& filePath, const AntenatalReportData& report,
                                 QString* errorMessage) {
    const QList<ZipEntry> entries = {
        ZipEntry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml().toUtf8()},
        ZipEntry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/document.xml"),
                 .data = buildAntenatalDocumentXml(report).toUtf8()},
        ZipEntry{.name = QByteArray("word/_rels/document.xml.rels"),
                 .data = documentRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/styles.xml"), .data = stylesXml().toUtf8()},
    };
    return writeStoredZip(filePath, entries, errorMessage);
}

bool exportMchReportToDocx(const QString& filePath, const MchReportData& report,
                           QString* errorMessage) {
    const QList<ZipEntry> entries = {
        ZipEntry{.name = QByteArray("[Content_Types].xml"), .data = contentTypesXml().toUtf8()},
        ZipEntry{.name = QByteArray("_rels/.rels"), .data = rootRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/document.xml"),
                 .data = buildMchDocumentXml(report).toUtf8()},
        ZipEntry{.name = QByteArray("word/_rels/document.xml.rels"),
                 .data = documentRelsXml().toUtf8()},
        ZipEntry{.name = QByteArray("word/styles.xml"), .data = stylesXml().toUtf8()},
    };
    return writeStoredZip(filePath, entries, errorMessage);
}
