#include "docxexport.hpp"

#include <QDate>
#include <QLocale>
#include <QStringList>
#include <QVector>
#include <algorithm>
#include <array>

#include "antenatalreport.hpp"
#include "docxwriter.hpp"
#include "mchreport.hpp"
#include "reportengine.hpp"

namespace {

QString paddedCount(int value) { return QString("%1").arg(value, 2, 10, QChar('0')); }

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

class ConsultationSections {
  public:
    static void addAttendance(WordDocument& doc, const ConsultationReportData& report) {
        doc.addParagraph("ATTENDANCE", false, true, false, 28, false, 120);

        const QVector<int> attendanceWidths =
            doc.fitWidths({2800, 900, 850, 950, 800, 850, 900, 1000});
        int attendanceNumericWidth = 0;
        for (int i = 1; i < attendanceWidths.size(); ++i) {
            attendanceNumericWidth += attendanceWidths[i];
        }

        QString attendanceRows;
        attendanceRows +=
            "<w:tr>" +
            WordDocument::cellXml("PARTICULARS", attendanceWidths[0], 1, true, true, 20, true,
                                  "restart") +
            WordDocument::cellXml("NUMBERS", attendanceNumericWidth, 7, true, true, 20, true) +
            "</w:tr>";

        const QStringList labels = ConsultationReportData::ageGroupLabels();
        attendanceRows +=
            "<w:tr>" +
            WordDocument::cellXml("", attendanceWidths[0], 1, true, true, 20, true, "continue") +
            WordDocument::cellXml("TOTAL", attendanceWidths[1], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            attendanceRows += WordDocument::cellXml(labels[age], attendanceWidths[2 + age], 1, true,
                                                    true, 14, true);
        }
        attendanceRows += "</w:tr>";

        attendanceRows +=
            "<w:tr>" +
            WordDocument::cellXml("TOTAL ATTENDANCE", attendanceWidths[0], 1, false, true, 20) +
            WordDocument::cellXml(numberText(report.attendance.total), attendanceNumericWidth, 7,
                                  true, true, 20) +
            "</w:tr>";

        const auto appendAttendanceSexRow = [&](const QString& sex, int total,
                                                std::size_t sexIndex) {
            attendanceRows +=
                "<w:tr>" + WordDocument::cellXml(sex, attendanceWidths[0], 1, false, true, 20) +
                WordDocument::cellXml(numberText(total), attendanceWidths[1], 1, true, true, 20);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                attendanceRows += WordDocument::cellXml(
                    paddedCount(
                        report.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]),
                    attendanceWidths[2 + age], 1, true, false, 18);
            }
            attendanceRows += "</w:tr>";
        };
        appendAttendanceSexRow("MALE", report.attendance.bySex.maleTotal(), 0);
        appendAttendanceSexRow("FEMALE", report.attendance.bySex.femaleTotal(), 1);

        doc.addTable(attendanceWidths, attendanceRows);
        doc.addEmptyParagraph();
    }

    static void addSelectedCases(WordDocument& doc, const ConsultationReportData& report) {
        doc.addParagraph("TOTAL NUMBER OF SELECTED CASES", false, true, false, 28, false, 120);

        const QVector<int> selectedWidths = doc.fitWidths({6452, 2898});
        QString selectedRows;
        selectedRows +=
            "<w:tr>" + WordDocument::cellXml("", selectedWidths[0], 1, true, true, 20, true) +
            WordDocument::cellXml("NUMBER REGISTERED", selectedWidths[1], 1, true, true, 20, true) +
            "</w:tr>";
        for (const SelectedCaseRow& row : report.selectedCases) {
            selectedRows +=
                "<w:tr>" +
                WordDocument::cellXml(row.label, selectedWidths[0], 1, false, false, 18) +
                WordDocument::cellXml(paddedCount(row.count), selectedWidths[1], 1, false, false,
                                      18) +
                "</w:tr>";
        }
        doc.addTable(selectedWidths, selectedRows);
        doc.addEmptyParagraph();
    }

    static void addAilments(WordDocument& doc, const ConsultationReportData& report) {
        doc.addParagraph("AILMENTS/ CASES DIAGNOSED", false, true, false, 28, false, 120);

        const QVector<int> ailmentWidths =
            doc.fitWidths({440, 1484, 586, 586, 586, 586, 586, 474, 698, 586, 586, 586, 586, 587});
        const QStringList shortLabels = ConsultationReportData::ageGroupShortLabels();
        QString ailmentRows;

        QString headerTop =
            "<w:tr>" + WordDocument::cellXml("", ailmentWidths[0], 1, true, true, 16, true) +
            WordDocument::cellXml("AILMENT", ailmentWidths[1], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int width = ailmentWidths[2 + (age * 2)] + ailmentWidths[3 + (age * 2)];
            headerTop += WordDocument::cellXml(shortLabels[age], width, 2, true, true, 14, true);
        }
        headerTop += "</w:tr>";
        ailmentRows += headerTop;

        QString headerSub = "<w:tr>" +
                            WordDocument::cellXml("", ailmentWidths[0], 1, true, true, 16, true) +
                            WordDocument::cellXml("", ailmentWidths[1], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            headerSub +=
                WordDocument::cellXml("M", ailmentWidths[2 + (age * 2)], 1, true, true, 14, true);
            headerSub +=
                WordDocument::cellXml("F", ailmentWidths[3 + (age * 2)], 1, true, true, 14, true);
        }
        headerSub += "</w:tr>";
        ailmentRows += headerSub;

        for (int rowIndex = 0; rowIndex < report.ailments.size(); ++rowIndex) {
            const AilmentRow& row = report.ailments[rowIndex];
            QString rowXml = "<w:tr>" +
                             WordDocument::cellXml(QString::number(rowIndex + 1), ailmentWidths[0],
                                                   1, true, true, 16) +
                             WordDocument::cellXml(row.label, ailmentWidths[1], 1, false, true, 16);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rowXml += WordDocument::cellXml(
                    paddedCount(row.counts.counts[static_cast<std::size_t>(age)][0]),
                    ailmentWidths[2 + (age * 2)], 1, true, false, 14);
                rowXml += WordDocument::cellXml(
                    paddedCount(row.counts.counts[static_cast<std::size_t>(age)][1]),
                    ailmentWidths[3 + (age * 2)], 1, true, false, 14);
            }
            rowXml += "</w:tr>";
            ailmentRows += rowXml;
        }
        doc.addTable(ailmentWidths, ailmentRows);
    }

    static QString referralsTableXml(const ReferralReport& referrals, int contentWidth) {
        const QVector<int> widths = WordDocument::fitWidths(
            {2600, 800, 800, 800, 700, 700, 700, 700, 700, 700}, contentWidth);
        const QStringList labels = ConsultationReportData::ageGroupLabels();
        QString rows;
        rows += "<w:tr>" +
                WordDocument::cellXml("REFERRED TO", widths[0], 1, true, true, 16, true) +
                WordDocument::cellXml("TOTAL", widths[1], 1, true, true, 16, true) +
                WordDocument::cellXml("MALE", widths[2], 1, true, true, 16, true) +
                WordDocument::cellXml("FEMALE", widths[3], 1, true, true, 16, true);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            rows += WordDocument::cellXml(labels[age], widths[4 + age], 1, true, true, 12, true);
        }
        rows += "</w:tr>";

        if (referrals.byDestination.isEmpty()) {
            int totalWidth = 0;
            for (const int width : widths) {
                totalWidth += width;
            }
            rows += "<w:tr>" +
                    WordDocument::cellXml("No referrals recorded for this period.", totalWidth, 10,
                                          true, false, 16) +
                    "</w:tr>";
        } else {
            for (const ReferralDestinationRow& row : referrals.byDestination) {
                rows += "<w:tr>" +
                        WordDocument::cellXml(row.destination, widths[0], 1, false, false, 14) +
                        WordDocument::cellXml(numberText(row.counts.total()), widths[1], 1, true,
                                              false, 14) +
                        WordDocument::cellXml(numberText(row.counts.maleTotal()), widths[2], 1,
                                              true, false, 14) +
                        WordDocument::cellXml(numberText(row.counts.femaleTotal()), widths[3], 1,
                                              true, false, 14);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    const int value = row.counts.counts[static_cast<std::size_t>(age)][0] +
                                      row.counts.counts[static_cast<std::size_t>(age)][1];
                    rows += WordDocument::cellXml(paddedCount(value), widths[4 + age], 1, true,
                                                  false, 14);
                }
                rows += "</w:tr>";
            }
        }

        rows +=
            "<w:tr>" + WordDocument::cellXml("TOTAL", widths[0], 1, false, true, 16) +
            WordDocument::cellXml(numberText(referrals.total()), widths[1], 1, true, true, 16) +
            WordDocument::cellXml(numberText(referrals.maleTotal()), widths[2], 1, true, true, 16) +
            WordDocument::cellXml(numberText(referrals.femaleTotal()), widths[3], 1, true, true,
                                  16);
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int value = referrals.counts.counts[static_cast<std::size_t>(age)][0] +
                              referrals.counts.counts[static_cast<std::size_t>(age)][1];
            rows += WordDocument::cellXml(paddedCount(value), widths[4 + age], 1, true, true, 14);
        }
        rows += "</w:tr>";
        return WordDocument::tableXml(widths, rows);
    }

    static void addReferrals(WordDocument& doc, const ReferralReport& referrals) {
        doc.addParagraph("REFERRALS", false, true, false, 28, false, 120);
        doc.addXml(referralsTableXml(referrals, doc.contentWidth()));
        doc.addEmptyParagraph();
    }
};

class ConsultationDocxBuilder {
  public:
    explicit ConsultationDocxBuilder(const ConsultationReportData& report)
        : m_report(report), m_doc(false) {}

    QString build() {
        const ConsultationReportData& report = m_report;
        m_doc.addParagraph("CONSULTATION DEPARTMENT", true, true, true, 28, false, 0);
        m_doc.addParagraph("REPORT FOR THE MONTH ENDING " + report.periodEndingText(), true, true,
                           true, 28, false, 240);
        ConsultationSections::addAttendance(m_doc, m_report);
        ConsultationSections::addReferrals(m_doc, m_report.referrals);
        ConsultationSections::addSelectedCases(m_doc, m_report);
        ConsultationSections::addAilments(m_doc, m_report);

        return m_doc.toXml();
    }

  private:
    const ConsultationReportData& m_report;
    WordDocument m_doc;
};

class BiannualDocxBuilder {
  public:
    explicit BiannualDocxBuilder(const PeriodReportData& report) : m_report(report), m_doc(false) {}

    QString build() {
        const PeriodReportData& report = m_report;
        m_doc.addParagraph("CONSULTATION DEPARTMENT", true, true, true, 28, false, 0);
        m_doc.addParagraph(report.reportTitle(), true, true, true, 28, false, 120);
        m_doc.addParagraph(report.periodLabel(), true, false, false, 22, false, 240);
        ConsultationSections::addAttendance(m_doc, m_report.aggregate);
        ConsultationSections::addReferrals(m_doc, m_report.aggregate.referrals);
        ConsultationSections::addSelectedCases(m_doc, m_report.aggregate);
        ConsultationSections::addAilments(m_doc, m_report.aggregate);
        return m_doc.toXml();
    }

  private:
    const PeriodReportData& m_report;
    WordDocument m_doc;
};

class AnnualDocxBuilder {
  public:
    explicit AnnualDocxBuilder(const PeriodReportData& report) : m_report(report), m_doc(true) {}

    QString build() {
        addHeaderAndOverview();
        addAttendanceSection();
        addSelectedCasesSection();
        addAilmentsSection();
        addReattendancesSection();
        return m_doc.toXml();
    }

  private:
    void addHeaderAndOverview() {
        const PeriodReportData& report = m_report;
        const ConsultationReportData& agg = report.aggregate;
        const int monthCount = report.monthCount();
        m_doc.addParagraph("MEDICAL DEPARTMENT", true, true, true, 28, false, 0);
        m_doc.addParagraph(report.reportTitle(), true, true, true, 28, false, 120);
        m_doc.addParagraph(report.periodLabel() + "   |   Prepared " +
                               QDate::currentDate().toString("d MMMM yyyy"),
                           true, false, false, 20, false, 180);
        m_doc.addParagraph("This report brings together the " + QString::number(monthCount) +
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

        m_doc.addParagraph("The year at a glance", false, true, false, 26, false, 120);
        m_doc.addParagraph(
            "Attendance. There were " + numberText(agg.attendance.total) + " attendances in " +
                QString::number(monthCount) + " months, about " +
                numberText(monthCount > 0 ? agg.attendance.total / monthCount : 0) +
                " a month, ranging from " + numberText(lowCount < 0 ? 0 : lowCount) + " in " +
                monthNameText(lowMonth) + " to " + numberText(peakCount < 0 ? 0 : peakCount) +
                " in " + monthNameText(peakMonth) + ". Female clients made up " +
                percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total) +
                " of attendance.",
            false, false, false, 20, false, 120);
    }

    void addAttendanceSection() {
        const PeriodReportData& report = m_report;
        const ConsultationReportData& agg = report.aggregate;
        const QStringList ageLabels = ConsultationReportData::ageGroupLabels();
        // 1. Attendance.
        m_doc.addParagraph("1. Attendance", false, true, false, 28, false, 120);
        m_doc.addParagraph(
            "Table 1. Monthly attendance by sex and age group, " + report.periodLabel(), false,
            true, false, 20, false, 100);
        {
            const QVector<int> widths =
                m_doc.fitWidths({1500, 900, 850, 850, 950, 1740, 1740, 1740, 1740, 1740, 1740});
            QString rows =
                "<w:tr>" + WordDocument::cellXml("Month", widths[0], 1, true, true, 16, true) +
                WordDocument::cellXml("Total", widths[1], 1, true, true, 16, true) +
                WordDocument::cellXml("Male", widths[2], 1, true, true, 16, true) +
                WordDocument::cellXml("Female", widths[3], 1, true, true, 16, true) +
                WordDocument::cellXml("Female share", widths[4], 1, true, true, 16, true);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows +=
                    WordDocument::cellXml(ageLabels[age], widths[5 + age], 1, true, true, 14, true);
            }
            rows += "</w:tr>";
            for (const ConsultationReportData& m : report.monthly) {
                rows +=
                    "<w:tr>" +
                    WordDocument::cellXml(monthNameText(m.month), widths[0], 1, false, false, 14) +
                    WordDocument::cellXml(numberText(m.attendance.total), widths[1], 1, true, false,
                                          14) +
                    WordDocument::cellXml(numberText(m.attendance.bySex.maleTotal()), widths[2], 1,
                                          true, false, 14) +
                    WordDocument::cellXml(numberText(m.attendance.bySex.femaleTotal()), widths[3],
                                          1, true, false, 14) +
                    WordDocument::cellXml(
                        percentText(m.attendance.bySex.femaleTotal(), m.attendance.total),
                        widths[4], 1, true, false, 14);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    const int value = m.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                                      m.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
                    rows += WordDocument::cellXml(numberText(value), widths[5 + age], 1, true,
                                                  false, 14);
                }
                rows += "</w:tr>";
            }
            rows += "<w:tr>" + WordDocument::cellXml("Total", widths[0], 1, false, true, 16) +
                    WordDocument::cellXml(numberText(agg.attendance.total), widths[1], 1, true,
                                          true, 16) +
                    WordDocument::cellXml(numberText(agg.attendance.bySex.maleTotal()), widths[2],
                                          1, true, true, 16) +
                    WordDocument::cellXml(numberText(agg.attendance.bySex.femaleTotal()), widths[3],
                                          1, true, true, 16) +
                    WordDocument::cellXml(
                        percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total),
                        widths[4], 1, true, true, 16);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int value = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                                  agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
                rows +=
                    WordDocument::cellXml(numberText(value), widths[5 + age], 1, true, true, 16);
            }
            rows += "</w:tr>";
            m_doc.addTable(widths, rows);
        }
        m_doc.addParagraph(
            "Source: monthly attendance returns. Each month's total equals male plus "
            "female, and also the sum of the six age groups.",
            false, false, false, 16, false, 160);

        m_doc.addParagraph("1.1 Age and sex profile", false, true, false, 24, false, 100);
        m_doc.addParagraph(
            "Table 2. Annual attendance by sex and age group, " + report.periodLabel(), false, true,
            false, 20, false, 100);
        {
            const QVector<int> widths =
                m_doc.fitWidths({1400, 1800, 1800, 1800, 1800, 1800, 1800, 1400, 1500});
            QString rows =
                "<w:tr>" + WordDocument::cellXml("Sex", widths[0], 1, true, true, 16, true);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows +=
                    WordDocument::cellXml(ageLabels[age], widths[1 + age], 1, true, true, 14, true);
            }
            rows += WordDocument::cellXml("Total", widths[7], 1, true, true, 16, true) +
                    WordDocument::cellXml("Share of total", widths[8], 1, true, true, 16, true) +
                    "</w:tr>";
            const auto appendSexRow = [&](const QString& sex, std::size_t sexIndex, int total) {
                rows += "<w:tr>" + WordDocument::cellXml(sex, widths[0], 1, false, true, 16);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    rows += WordDocument::cellXml(
                        numberText(
                            agg.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]),
                        widths[1 + age], 1, true, false, 14);
                }
                rows += WordDocument::cellXml(numberText(total), widths[7], 1, true, false, 14) +
                        WordDocument::cellXml(percentText(total, agg.attendance.total), widths[8],
                                              1, true, false, 14) +
                        "</w:tr>";
            };
            appendSexRow("Male", 0, agg.attendance.bySex.maleTotal());
            appendSexRow("Female", 1, agg.attendance.bySex.femaleTotal());
            rows += "<w:tr>" + WordDocument::cellXml("Total", widths[0], 1, false, true, 16);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int value = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                                  agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
                rows +=
                    WordDocument::cellXml(numberText(value), widths[1 + age], 1, true, true, 14);
            }
            rows += WordDocument::cellXml(numberText(agg.attendance.total), widths[7], 1, true,
                                          true, 14) +
                    WordDocument::cellXml("100.0%", widths[8], 1, true, true, 14) + "</w:tr>";
            rows += "<w:tr>" + WordDocument::cellXml("Female share", widths[0], 1, false, true, 16);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int male = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0];
                const int female = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
                rows += WordDocument::cellXml(percentText(female, male + female), widths[1 + age],
                                              1, true, false, 14);
            }
            rows += WordDocument::cellXml(
                        percentText(agg.attendance.bySex.femaleTotal(), agg.attendance.total),
                        widths[7], 1, true, false, 14) +
                    WordDocument::cellXml("—", widths[8], 1, true, false, 14) + "</w:tr>";
            m_doc.addTable(widths, rows);
        }
    }

    void addSelectedCasesSection() {
        const PeriodReportData& report = m_report;
        const int monthCount = report.monthCount();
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
        // 2. Selected cases.
        m_doc.addParagraph("2. Selected cases", false, true, false, 28, false, 120);
        m_doc.addParagraph(
            "The selected-case table tracks 14 indicators: children served, five childhood "
            "conditions, two adult conditions, three cervical cancer indicators and three "
            "mortality "
            "indicators.",
            false, false, false, 20, false, 120);
        m_doc.addParagraph(
            "Table 3. Monthly selected cases and annual totals, " + report.periodLabel(), false,
            true, false, 20, false, 100);
        {
            const int monthWidth = monthCount > 0 ? std::min(950, 9900 / monthCount) : 0;
            QVector<int> widths;
            widths << 3400;
            for (int i = 0; i < monthCount; ++i) {
                widths << monthWidth;
            }
            widths << 1000 << 1100;
            widths = m_doc.fitWidths(widths);
            int tableWidth = 0;
            for (const int width : widths) {
                tableWidth += width;
            }
            QString rows =
                "<w:tr>" + WordDocument::cellXml("Indicator", widths[0], 1, true, true, 16, true);
            for (const ConsultationReportData& m : report.monthly) {
                rows += WordDocument::cellXml(shortMonthNameText(m.month), widths[1], 1, true, true,
                                              14, true);
            }
            rows +=
                WordDocument::cellXml("Total", widths[widths.size() - 2], 1, true, true, 14, true) +
                WordDocument::cellXml("Monthly average", widths[widths.size() - 1], 1, true, true,
                                      14, true) +
                "</w:tr>";

            const auto appendGroup = [&](const QString& title) {
                rows += "<w:tr>" +
                        WordDocument::cellXml(title, tableWidth, monthCount + 3, false, true, 16,
                                              true) +
                        "</w:tr>";
            };
            const auto appendSelectedRow = [&](int index) {
                int total = 0;
                rows += "<w:tr>" + WordDocument::cellXml(index >= 0 && index < selectedLabels.size()
                                                             ? selectedLabels[index]
                                                             : QString(),
                                                         widths[0], 1, false, false, 14);
                for (int mIndex = 0; mIndex < report.monthly.size(); ++mIndex) {
                    const ConsultationReportData& m = report.monthly[mIndex];
                    const int value = index >= 0 && index < m.selectedCases.size()
                                          ? m.selectedCases[index].count
                                          : 0;
                    total += value;
                    rows += WordDocument::cellXml(numberText(value), widths[1 + mIndex], 1, true,
                                                  false, 14);
                }
                const double average =
                    monthCount > 0 ? static_cast<double>(total) / monthCount : 0.0;
                rows += WordDocument::cellXml(numberText(total), widths[widths.size() - 2], 1, true,
                                              true, 14) +
                        WordDocument::cellXml(QString::number(average, 'f', 1),
                                              widths[widths.size() - 1], 1, true, false, 14) +
                        "</w:tr>";
            };

            appendGroup("CHILD HEALTH (0–5 YEARS)");
            for (int idx = 0; idx <= 5; ++idx) {
                appendSelectedRow(idx);
            }
            {
                int total = 0;
                rows += "<w:tr>" + WordDocument::cellXml("Total, five child conditions", widths[0],
                                                         1, false, true, 14);
                for (int mIndex = 0; mIndex < report.monthly.size(); ++mIndex) {
                    const ConsultationReportData& m = report.monthly[mIndex];
                    int value = 0;
                    for (int idx = 1; idx <= 5 && idx < m.selectedCases.size(); ++idx) {
                        value += m.selectedCases[idx].count;
                    }
                    total += value;
                    rows += WordDocument::cellXml(numberText(value), widths[1 + mIndex], 1, true,
                                                  false, 14);
                }
                const double average =
                    monthCount > 0 ? static_cast<double>(total) / monthCount : 0.0;
                rows += WordDocument::cellXml(numberText(total), widths[widths.size() - 2], 1, true,
                                              true, 14) +
                        WordDocument::cellXml(QString::number(average, 'f', 1),
                                              widths[widths.size() - 1], 1, true, false, 14) +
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
            m_doc.addTable(widths, rows);
        }
    }

    void addAilmentsSection() {
        const PeriodReportData& report = m_report;
        const ConsultationReportData& agg = report.aggregate;
        const int monthCount = report.monthCount();
        const QStringList ageLabels = ConsultationReportData::ageGroupLabels();
        const QStringList ailmentLabels = DiagnosisClassifier::ailmentLabels();
        const int allAilments = [&] {
            int total = 0;
            for (const AilmentRow& row : agg.ailments) {
                total += row.counts.total();
            }
            return total;
        }();
        // 3. Ailments.
        m_doc.addParagraph("3. Ailments and cases diagnosed", false, true, false, 28, false, 120);
        m_doc.addParagraph(
            "The ailment table records " + QString::number(static_cast<int>(agg.ailments.size())) +
                " line items a month by age group and sex, giving " + numberText(allAilments) +
                " line items over " + QString::number(monthCount) + " months.",
            false, false, false, 20, false, 120);
        m_doc.addParagraph("3.1 Annual and monthly ailment line items", false, true, false, 24,
                           false, 100);
        m_doc.addParagraph("Table 4. Ailment/case line items by age and sex, and by month, " +
                               report.periodLabel(),
                           false, true, false, 20, false, 100);
        {
            const int monthWidth =
                monthCount > 0 ? (15400 - 1900 - 6000 - 650 - 650) / monthCount : 0;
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
            widths = m_doc.fitWidths(widths);
            QString rows = "<w:tr>" + WordDocument::cellXml("Ailment", widths[0], 1, true, true, 14,
                                                            true, "restart");
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int width = widths[1 + (age * 2)] + widths[2 + (age * 2)];
                rows += WordDocument::cellXml(ageLabels[age], width, 2, true, true, 12, true);
            }
            const int annualCol = 1 + (REPORT_AGE_GROUP_COUNT * 2);
            rows += WordDocument::cellXml("Annual total", widths[annualCol], 1, true, true, 12,
                                          true, "restart");
            for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
                rows += WordDocument::cellXml(shortMonthNameText(report.monthly[mIndex].month),
                                              widths[annualCol + 1 + mIndex], 1, true, true, 12,
                                              true, "restart");
            }
            rows += WordDocument::cellXml("Share", widths[widths.size() - 1], 1, true, true, 12,
                                          true, "restart") +
                    "</w:tr><w:tr>";
            rows += WordDocument::cellXml("", widths[0], 1, true, true, 12, true, "continue");
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows += WordDocument::cellXml("M", widths[1 + (age * 2)], 1, true, true, 12, true);
                rows += WordDocument::cellXml("F", widths[2 + (age * 2)], 1, true, true, 12, true);
            }
            rows +=
                WordDocument::cellXml("", widths[annualCol], 1, true, true, 12, true, "continue");
            for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
                rows += WordDocument::cellXml("", widths[annualCol + 1 + mIndex], 1, true, true, 12,
                                              true, "continue");
            }
            rows += WordDocument::cellXml("", widths[widths.size() - 1], 1, true, true, 12, true,
                                          "continue") +
                    "</w:tr>";

            for (int rowIndex = 0; rowIndex < agg.ailments.size(); ++rowIndex) {
                const AilmentRow& row = agg.ailments[rowIndex];
                rows += "<w:tr>" + WordDocument::cellXml(ailmentLabels[rowIndex], widths[0], 1,
                                                         false, false, 12);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    rows += WordDocument::cellXml(
                        numberText(row.counts.counts[static_cast<std::size_t>(age)][0]),
                        widths[1 + (age * 2)], 1, true, false, 12);
                    rows += WordDocument::cellXml(
                        numberText(row.counts.counts[static_cast<std::size_t>(age)][1]),
                        widths[2 + (age * 2)], 1, true, false, 12);
                }
                rows += WordDocument::cellXml(numberText(row.counts.total()), widths[annualCol], 1,
                                              true, true, 12);
                for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
                    const ConsultationReportData& m = report.monthly[mIndex];
                    const int value =
                        rowIndex < m.ailments.size() ? m.ailments[rowIndex].counts.total() : 0;
                    rows += WordDocument::cellXml(numberText(value), widths[annualCol + 1 + mIndex],
                                                  1, true, false, 12);
                }
                rows += WordDocument::cellXml(percentText(row.counts.total(), allAilments),
                                              widths[widths.size() - 1], 1, true, false, 12) +
                        "</w:tr>";
            }
            // All ailments row.
            rows += "<w:tr>" + WordDocument::cellXml("All ailments", widths[0], 1, false, true, 12);
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                int male = 0;
                int female = 0;
                for (const AilmentRow& row : agg.ailments) {
                    male += row.counts.counts[static_cast<std::size_t>(age)][0];
                    female += row.counts.counts[static_cast<std::size_t>(age)][1];
                }
                rows += WordDocument::cellXml(numberText(male), widths[1 + (age * 2)], 1, true,
                                              true, 12);
                rows += WordDocument::cellXml(numberText(female), widths[2 + (age * 2)], 1, true,
                                              true, 12);
            }
            rows += WordDocument::cellXml(numberText(allAilments), widths[annualCol], 1, true, true,
                                          12);
            for (int mIndex = 0; mIndex < monthCount; ++mIndex) {
                int value = 0;
                for (const AilmentRow& row : report.monthly[mIndex].ailments) {
                    value += row.counts.total();
                }
                rows += WordDocument::cellXml(numberText(value), widths[annualCol + 1 + mIndex], 1,
                                              true, true, 12);
            }
            rows += WordDocument::cellXml("100.0%", widths[widths.size() - 1], 1, true, true, 12) +
                    "</w:tr>";
            m_doc.addTable(widths, rows);
        }
    }

    void addReattendancesSection() {
        const PeriodReportData& report = m_report;
        const ConsultationReportData& agg = report.aggregate;
        const int monthCount = report.monthCount();
        const QStringList ageLabels = ConsultationReportData::ageGroupLabels();
        // 4. Reattendances, referrals and deworming.
        m_doc.addParagraph("4. Reattendances, referrals and deworming", false, true, false, 28,
                           false, 120);
        m_doc.addParagraph("4.1 Reattendances and referrals", false, true, false, 24, false, 100);
        m_doc.addParagraph(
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
            widths = m_doc.fitWidths(widths);
            int tableWidth = 0;
            for (const int width : widths) {
                tableWidth += width;
            }

            QString rows = "<w:tr>" + WordDocument::cellXml("Month", widths[0], 1, true, true, 14,
                                                            true, "restart");
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int width = widths[1 + (age * 2)] + widths[2 + (age * 2)];
                rows += WordDocument::cellXml(ageLabels[age], width, 2, true, true, 12, true);
            }
            rows += WordDocument::cellXml("Total", widths[widths.size() - 1], 1, true, true, 14,
                                          true, "restart") +
                    "</w:tr><w:tr>";
            rows += WordDocument::cellXml("", widths[0], 1, true, true, 14, true, "continue");
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                rows += WordDocument::cellXml("M", widths[1 + (age * 2)], 1, true, true, 12, true);
                rows += WordDocument::cellXml("F", widths[2 + (age * 2)], 1, true, true, 12, true);
            }
            rows += WordDocument::cellXml("", widths[widths.size() - 1], 1, true, true, 14, true,
                                          "continue") +
                    "</w:tr>";

            const auto appendStatusBlock = [&](const QString& title, const auto& getter) {
                int reported = 0;
                for (const ConsultationReportData& m : report.monthly) {
                    if (getter(m).total() > 0) {
                        reported++;
                    }
                }
                rows += "<w:tr>" +
                        WordDocument::cellXml(title + " (" + QString::number(reported) + " of " +
                                                  QString::number(monthCount) + " months reported)",
                                              tableWidth, 14, false, true, 16, true) +
                        "</w:tr>";
                for (const ConsultationReportData& m : report.monthly) {
                    const AgeSexMatrix& matrix = getter(m);
                    if (matrix.total() == 0) {
                        continue;
                    }
                    rows += "<w:tr>" + WordDocument::cellXml(monthNameText(m.month), widths[0], 1,
                                                             false, false, 14);
                    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                        rows += WordDocument::cellXml(
                            numberText(matrix.counts[static_cast<std::size_t>(age)][0]),
                            widths[1 + (age * 2)], 1, true, false, 12);
                        rows += WordDocument::cellXml(
                            numberText(matrix.counts[static_cast<std::size_t>(age)][1]),
                            widths[2 + (age * 2)], 1, true, false, 12);
                    }
                    rows += WordDocument::cellXml(numberText(matrix.total()),
                                                  widths[widths.size() - 1], 1, true, true, 12) +
                            "</w:tr>";
                }
                const AgeSexMatrix& totalMatrix = getter(agg);
                rows += "<w:tr>" +
                        WordDocument::cellXml("Reported total", widths[0], 1, false, true, 14);
                for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                    rows += WordDocument::cellXml(
                        numberText(totalMatrix.counts[static_cast<std::size_t>(age)][0]),
                        widths[1 + (age * 2)], 1, true, true, 12);
                    rows += WordDocument::cellXml(
                        numberText(totalMatrix.counts[static_cast<std::size_t>(age)][1]),
                        widths[2 + (age * 2)], 1, true, true, 12);
                }
                rows += WordDocument::cellXml(numberText(totalMatrix.total()),
                                              widths[widths.size() - 1], 1, true, true, 12) +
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
            m_doc.addTable(widths, rows);
        }

        m_doc.addParagraph("Referrals by destination, " + report.periodLabel(), false, true, false,
                           20, false, 100);
        m_doc.addXml(ConsultationSections::referralsTableXml(agg.referrals, m_doc.contentWidth()));

        m_doc.addParagraph("4.2 Deworming", false, true, false, 24, false, 100);
        m_doc.addParagraph("Deworming activity is not recorded in the HMIS database.", false, false,
                           false, 18, false, 120);
    }

    const PeriodReportData& m_report;
    WordDocument m_doc;
};

class AntenatalDocxBuilder {
  public:
    explicit AntenatalDocxBuilder(const AntenatalReportData& report)
        : m_report(report), m_doc(true) {}

    QString build() {
        addHeader();
        addIndicators();
        addRegister();
        return m_doc.toXml();
    }

  private:
    void addHeader() {
        const AntenatalReportData& report = m_report;
        m_doc.addParagraph("ANTENATAL CARE REPORT", true, true, true, 28, false, 0);
        m_doc.addParagraph("Reporting month: " + report.periodLabel(), true, false, false, 22,
                           false, 240);
        m_doc.addParagraph("ANC Indicators", false, true, false, 24, false, 120);
    }

    void addIndicators() {
        const AntenatalReportData& report = m_report;
        const QVector<int> indicatorWidths = m_doc.fitWidths({11500, 4000});
        QString indicatorRows =
            "<w:tr>" +
            WordDocument::cellXml("INDICATOR", indicatorWidths[0], 1, false, true, 18, true) +
            WordDocument::cellXml("COUNT", indicatorWidths[1], 1, true, true, 18, true) + "</w:tr>";
        for (const AntenatalIndicator& indicator : antenatalIndicators(report)) {
            indicatorRows +=
                "<w:tr>" +
                WordDocument::cellXml(indicator.label, indicatorWidths[0], 1, false, false, 18) +
                WordDocument::cellXml(numberText(indicator.count), indicatorWidths[1], 1, true,
                                      false, 18) +
                "</w:tr>";
        }
        m_doc.addTable(indicatorWidths, indicatorRows);
        m_doc.addEmptyParagraph();
    }

    void addRegister() {
        const AntenatalReportData& report = m_report;
        m_doc.addParagraph("ANC Register — " + report.periodLabel(), false, true, false, 24, false,
                           120);
        const QVector<int> recordWidths =
            m_doc.fitWidths({1000, 900, 1000, 900, 1200, 1100, 900, 1000, 1000, 1200, 1200, 4100});
        int totalRecordWidth = 0;
        for (const int width : recordWidths) {
            totalRecordWidth += width;
        }

        QString recordRows =
            "<w:tr>" + WordDocument::cellXml("DATE", recordWidths[0], 1, true, true, 14, true) +
            WordDocument::cellXml("SERIAL", recordWidths[1], 1, true, true, 14, true) +
            WordDocument::cellXml("CLIENT NO", recordWidths[2], 1, true, true, 14, true) +
            WordDocument::cellXml("ANC VISIT", recordWidths[3], 1, true, true, 14, true) +
            WordDocument::cellXml("REFERRAL", recordWidths[4], 1, true, true, 14, true) +
            WordDocument::cellXml("IPT DOSE", recordWidths[5], 1, true, true, 14, true) +
            WordDocument::cellXml("IRON", recordWidths[6], 1, true, true, 14, true) +
            WordDocument::cellXml("FOLIC ACID", recordWidths[7], 1, true, true, 14, true) +
            WordDocument::cellXml("FREE LLIN", recordWidths[8], 1, true, true, 14, true) +
            WordDocument::cellXml("SYPHILIS", recordWidths[9], 1, true, true, 14, true) +
            WordDocument::cellXml("PMTCT", recordWidths[10], 1, true, true, 14, true) +
            WordDocument::cellXml("ART REGIMEN", recordWidths[11], 1, true, true, 14, true) +
            "</w:tr>";

        if (report.records.isEmpty()) {
            recordRows +=
                "<w:tr>" +
                WordDocument::cellXml("No antenatal care records were recorded for this month.",
                                      totalRecordWidth, 12, true, false, 16) +
                "</w:tr>";
        } else {
            for (const AntenatalVisit& visit : report.records) {
                recordRows +=
                    "<w:tr>" +
                    WordDocument::cellXml(visit.dateRecorded, recordWidths[0], 1, true, false, 12) +
                    WordDocument::cellXml(visit.serialNo, recordWidths[1], 1, true, false, 12) +
                    WordDocument::cellXml(visit.clientNo, recordWidths[2], 1, true, false, 12) +
                    WordDocument::cellXml(visit.ancVisit, recordWidths[3], 1, true, false, 12) +
                    WordDocument::cellXml(visit.referralStatus, recordWidths[4], 1, true, false,
                                          12) +
                    WordDocument::cellXml(visit.iptDose, recordWidths[5], 1, true, false, 12) +
                    WordDocument::cellXml(visit.iron, recordWidths[6], 1, true, false, 12) +
                    WordDocument::cellXml(visit.folicAcid, recordWidths[7], 1, true, false, 12) +
                    WordDocument::cellXml(visit.freeLlin, recordWidths[8], 1, true, false, 12) +
                    WordDocument::cellXml(visit.syphilis, recordWidths[9], 1, true, false, 12) +
                    WordDocument::cellXml(visit.pmtctCode, recordWidths[10], 1, true, false, 12) +
                    WordDocument::cellXml(visit.art, recordWidths[11], 1, false, false, 12) +
                    "</w:tr>";
            }
        }
        m_doc.addTable(recordWidths, recordRows);
    }

    const AntenatalReportData& m_report;
    WordDocument m_doc;
};

class MchDocxBuilder {
  public:
    explicit MchDocxBuilder(const MchReportData& report) : m_report(report), m_doc(true) {}

    QString build() {
        addHeader();
        addFamilyPlanningAndAntenatal();
        addMaternityAndAttendance();
        addYoungChildClinic();
        addImmunization();
        addScreening();
        addNarratives();
        return m_doc.toXml();
    }

  private:
    void addMultilineParagraphs(const QString& text, int halfPoints = 20) {
        const QStringList lines = text.split('\n');
        for (const QString& line : lines) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) {
                m_doc.addParagraph(trimmed, false, false, false, halfPoints, false, 80);
            }
        }
    }

    void addHeader() {
        const MchReportData& report = m_report;
        m_doc.addParagraph(
            "MIDWIFERY DEPARTMENT REPORT FOR THE MONTH OF " + report.periodLabel().toUpper() + ".",
            true, true, true, 26, false, 160);
        m_doc.addParagraph(mchIntroText(report), false, false, false, 20, false, 160);
    }

    void addFamilyPlanningAndAntenatal() {
        const MchReportData& report = m_report;
        m_doc.addParagraph("FAMILY PLANNING UNIT.", false, true, true, 22, false, 80);
        m_doc.addParagraph(mchFamilyPlanningNarrative(report), false, false, false, 20, false, 120);

        const QVector<int> twoColumnWidths = m_doc.fitWidths({11000, 4500});
        const auto buildTwoColumnRows = [&](const QString& headerLeft,
                                            const QList<MchLabeledCount>& rows,
                                            bool highlightTotal) {
            QString tableRows =
                "<w:tr>" +
                WordDocument::cellXml(headerLeft, twoColumnWidths[0], 1, true, true, 16, true) +
                WordDocument::cellXml("NUMBER REGISTERED", twoColumnWidths[1], 1, true, true, 16,
                                      true) +
                "</w:tr>";
            for (const MchLabeledCount& row : rows) {
                const bool bold =
                    highlightTotal && row.label == QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED");
                tableRows +=
                    "<w:tr>" +
                    WordDocument::cellXml(row.label, twoColumnWidths[0], 1, false, bold, 16) +
                    WordDocument::cellXml(paddedCount(row.count), twoColumnWidths[1], 1, true, bold,
                                          16) +
                    "</w:tr>";
            }
            return tableRows;
        };

        m_doc.addTable(twoColumnWidths,
                       buildTwoColumnRows(QStringLiteral("FAMILY PLANNING SERVICE"),
                                          mchFamilyPlanningRows(report), true));
        m_doc.addEmptyParagraph();

        m_doc.addParagraph("ANTENATAL CARE", false, true, true, 22, false, 80);
        m_doc.addParagraph(mchAntenatalNarrative(report), false, false, false, 20, false, 120);
        m_doc.addTable(twoColumnWidths, buildTwoColumnRows(QStringLiteral("ANTENATAL SERVICE"),
                                                           mchAntenatalRows(report), true));
        m_doc.addEmptyParagraph();
    }

    void addMaternityAndAttendance() {
        const MchReportData& report = m_report;
        const QVector<int> twoColumnWidths = m_doc.fitWidths({11000, 4500});
        m_doc.addParagraph("MATERNITY AND DELIVERIES.", false, true, true, 22, false, 80);
        m_doc.addParagraph(mchMaternitySummary(report), false, false, false, 20, false, 120);
        addMultilineParagraphs(report.maternity.cases);

        m_doc.addParagraph("ANC, F.P and MATERNITY ATTENDANCE", false, true, true, 22, false, 80);
        const QStringList ageLabels = mchAgeGroupLabels();
        const QVector<int> ageTableWidths =
            m_doc.fitWidths({3200, 2000, 2000, 2000, 2000, 2000, 2000});
        QString ageRows = "<w:tr>" + WordDocument::cellXml("AGE RANGE", ageTableWidths[0], 1, true,
                                                           true, 16, true);
        for (int i = 0; i < ageLabels.size(); ++i) {
            ageRows += WordDocument::cellXml(ageLabels.at(i), ageTableWidths[1 + i], 1, true, true,
                                             14, true);
        }
        ageRows +=
            WordDocument::cellXml("TOTAL", ageTableWidths[6], 1, true, true, 16, true) + "</w:tr>";

        const auto appendAgeRow = [&](const QString& label, const MchAgeCounts& counts) {
            ageRows +=
                "<w:tr>" + WordDocument::cellXml(label, ageTableWidths[0], 1, false, false, 16);
            int total = 0;
            for (int i = 0; i < kMchAgeGroupCount; ++i) {
                const int count = counts[static_cast<std::size_t>(i)];
                total += count;
                ageRows += WordDocument::cellXml(paddedCount(count), ageTableWidths[1 + i], 1, true,
                                                 false, 16);
            }
            ageRows +=
                WordDocument::cellXml(paddedCount(total), ageTableWidths[6], 1, true, true, 16) +
                "</w:tr>";
        };
        appendAgeRow(QStringLiteral("Family planning clients"), report.familyPlanning.clientsByAge);
        appendAgeRow(QStringLiteral("Antenatal mothers"), report.anc.mothersByAge);
        appendAgeRow(QStringLiteral("Mothers who delivered"), report.maternity.deliveredByAge);
        m_doc.addTable(ageTableWidths, ageRows);
        m_doc.addEmptyParagraph();

        m_doc.addParagraph("MATERNITY SERVICES", false, true, true, 22, false, 80);
        QString maternityRows = "<w:tr>" +
                                WordDocument::cellXml("MATERNITY SERVICES", twoColumnWidths[0], 1,
                                                      true, true, 16, true) +
                                WordDocument::cellXml("NUMBER REGISTERED", twoColumnWidths[1], 1,
                                                      true, true, 16, true) +
                                "</w:tr>";
        for (const MchLabeledCount& row : mchMaternityServiceRows(report)) {
            maternityRows +=
                "<w:tr>" +
                WordDocument::cellXml(row.label, twoColumnWidths[0], 1, false, false, 16) +
                WordDocument::cellXml(paddedCount(row.count), twoColumnWidths[1], 1, true, false,
                                      16) +
                "</w:tr>";
        }
        m_doc.addTable(twoColumnWidths, maternityRows);
        m_doc.addEmptyParagraph();
    }

    void addYoungChildClinic() {
        const MchReportData& report = m_report;
        m_doc.addParagraph("YOUNG CHILD CLINIC (YCC)", false, true, true, 22, false, 80);
        m_doc.addParagraph(mchYccNarrative(report), false, false, false, 20, false, 120);

        const QStringList yccLabels = mchYccAgeGroupLabels();
        m_doc.addParagraph("YCC Attendance", false, true, false, 20, false, 60);

        QVector<int> attendanceWidths;
        attendanceWidths << 1800;
        for (int i = 0; i < 14; ++i) {
            attendanceWidths << 860;
        }
        attendanceWidths << 1500;
        attendanceWidths = m_doc.fitWidths(attendanceWidths);

        QString attendanceRows;
        attendanceRows += "<w:tr>" + WordDocument::cellXml("AGE RANGE", attendanceWidths[0], 1,
                                                           true, true, 13, true, "restart");
        for (int i = 0; i < kYccAgeGroupCount; ++i) {
            attendanceRows += WordDocument::cellXml(
                yccLabels.at(i), attendanceWidths[1 + (i * 2)] * 2, 2, true, true, 12, true);
        }
        attendanceRows += WordDocument::cellXml("TOTAL", attendanceWidths[15], 1, true, true, 13,
                                                true, "restart") +
                          "</w:tr>";

        attendanceRows += "<w:tr>" + WordDocument::cellXml("", attendanceWidths[0], 1, true, true,
                                                           12, true, "continue");
        for (int i = 0; i < kYccAgeGroupCount; ++i) {
            attendanceRows +=
                WordDocument::cellXml("M", attendanceWidths[1 + (i * 2)], 1, true, true, 12, true) +
                WordDocument::cellXml("F", attendanceWidths[2 + (i * 2)], 1, true, true, 12, true);
        }
        attendanceRows +=
            WordDocument::cellXml("", attendanceWidths[15], 1, true, true, 12, true, "continue") +
            "</w:tr>";

        int attendanceGrandTotal = 0;
        attendanceRows +=
            "<w:tr>" + WordDocument::cellXml("NUMBER", attendanceWidths[0], 1, true, false, 13);
        for (int age = 0; age < kYccAgeGroupCount; ++age) {
            const MchSexCount& count = report.yccAttendance[static_cast<std::size_t>(age)];
            attendanceGrandTotal += count.total();
            attendanceRows +=
                WordDocument::cellXml(paddedCount(count.male), attendanceWidths[1 + (age * 2)], 1,
                                      true, false, 12) +
                WordDocument::cellXml(paddedCount(count.female), attendanceWidths[2 + (age * 2)], 1,
                                      true, false, 12);
        }
        attendanceRows += WordDocument::cellXml(paddedCount(attendanceGrandTotal),
                                                attendanceWidths[15], 1, true, true, 13) +
                          "</w:tr>";
        m_doc.addTable(attendanceWidths, attendanceRows);
        m_doc.addEmptyParagraph();
    }

    void addImmunization() {
        const MchReportData& report = m_report;
        m_doc.addParagraph("Immunization", false, true, false, 20, false, 60);
        const QStringList yccLabels = mchYccAgeGroupLabels();
        const QStringList antigenLabels = mchImmunizationAntigenLabels();
        QVector<int> immunizationWidths;
        immunizationWidths << 1700;
        for (int i = 0; i < 12; ++i) {
            immunizationWidths << 1000;
        }
        immunizationWidths << 1300;
        immunizationWidths = m_doc.fitWidths(immunizationWidths);

        QString immunizationRows;
        immunizationRows += "<w:tr>" + WordDocument::cellXml("AGE RANGE", immunizationWidths[0], 1,
                                                             true, true, 12, true, "restart");
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            immunizationRows += WordDocument::cellXml(antigenLabels.at(antigen),
                                                      immunizationWidths[1 + (antigen * 2)] * 2, 2,
                                                      true, true, 10, true);
        }
        immunizationRows += WordDocument::cellXml("TOTAL", immunizationWidths[13], 1, true, true,
                                                  12, true, "restart") +
                            "</w:tr>";

        immunizationRows += "<w:tr>" + WordDocument::cellXml("", immunizationWidths[0], 1, true,
                                                             true, 10, true, "continue");
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            immunizationRows += WordDocument::cellXml("M", immunizationWidths[1 + (antigen * 2)], 1,
                                                      true, true, 10, true) +
                                WordDocument::cellXml("F", immunizationWidths[2 + (antigen * 2)], 1,
                                                      true, true, 10, true);
        }
        immunizationRows +=
            WordDocument::cellXml("", immunizationWidths[13], 1, true, true, 10, true, "continue") +
            "</w:tr>";

        std::array<int, kMchAntigenCount> columnMale{};
        std::array<int, kMchAntigenCount> columnFemale{};
        int immunizationGrandTotal = 0;
        for (int age = 0; age < kYccAgeGroupCount; ++age) {
            immunizationRows +=
                "<w:tr>" + WordDocument::cellXml(yccLabels.at(age), immunizationWidths[0], 1, false,
                                                 false, 12);
            int rowTotal = 0;
            for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
                const MchSexCount& count = report.immunization[static_cast<std::size_t>(age)]
                                                              [static_cast<std::size_t>(antigen)];
                columnMale[static_cast<std::size_t>(antigen)] += count.male;
                columnFemale[static_cast<std::size_t>(antigen)] += count.female;
                rowTotal += count.total();
                immunizationRows += WordDocument::cellXml(paddedCount(count.male),
                                                          immunizationWidths[1 + (antigen * 2)], 1,
                                                          true, false, 11) +
                                    WordDocument::cellXml(paddedCount(count.female),
                                                          immunizationWidths[2 + (antigen * 2)], 1,
                                                          true, false, 11);
            }
            immunizationGrandTotal += rowTotal;
            immunizationRows += WordDocument::cellXml(paddedCount(rowTotal), immunizationWidths[13],
                                                      1, true, true, 11) +
                                "</w:tr>";
        }

        immunizationRows +=
            "<w:tr>" + WordDocument::cellXml("TOTAL", immunizationWidths[0], 1, true, true, 12);
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            immunizationRows +=
                WordDocument::cellXml(paddedCount(columnMale[static_cast<std::size_t>(antigen)]),
                                      immunizationWidths[1 + (antigen * 2)], 1, true, true, 11) +
                WordDocument::cellXml(paddedCount(columnFemale[static_cast<std::size_t>(antigen)]),
                                      immunizationWidths[2 + (antigen * 2)], 1, true, true, 11);
        }
        immunizationRows += WordDocument::cellXml(paddedCount(immunizationGrandTotal),
                                                  immunizationWidths[13], 1, true, true, 11) +
                            "</w:tr>";
        m_doc.addTable(immunizationWidths, immunizationRows);
        m_doc.addEmptyParagraph();
    }

    void addScreening() {
        const MchReportData& report = m_report;
        const QVector<int> screeningWidths = m_doc.fitWidths({6500, 3000, 3000, 3000});
        QString screeningRows =
            "<w:tr>" + WordDocument::cellXml("", screeningWidths[0], 1, true, true, 16, true) +
            WordDocument::cellXml("Static", screeningWidths[1], 1, true, true, 16, true) +
            WordDocument::cellXml("Outreach", screeningWidths[2], 1, true, true, 16, true) +
            WordDocument::cellXml("Tested positive (at both)", screeningWidths[3], 1, true, true,
                                  16, true) +
            "</w:tr>";
        const auto appendScreeningRow = [&](const QString& label, const MchScreeningRow& row) {
            screeningRows += "<w:tr>" +
                             WordDocument::cellXml(label, screeningWidths[0], 1, false, false, 15) +
                             WordDocument::cellXml(paddedCount(row.stat), screeningWidths[1], 1,
                                                   true, false, 15) +
                             WordDocument::cellXml(paddedCount(row.outreach), screeningWidths[2], 1,
                                                   true, false, 15) +
                             WordDocument::cellXml(paddedCount(row.positive), screeningWidths[3], 1,
                                                   true, false, 15) +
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
        m_doc.addTable(screeningWidths, screeningRows);
        m_doc.addEmptyParagraph();
    }

    void addNarratives() {
        const MchReportData& report = m_report;
        m_doc.addParagraph("HOME VISIT", false, true, true, 22, false, 80);
        addMultilineParagraphs(report.narratives.homeVisit);

        m_doc.addParagraph("Special thanks", false, true, false, 22, false, 80);
        addMultilineParagraphs(report.narratives.closingRemarks);
        m_doc.addParagraph("MCH DEPARTMENT", true, true, false, 20, false, 0);
    }

    const MchReportData& m_report;
    WordDocument m_doc;
};

}  // namespace

bool exportConsultationReportToDocx(const QString& filePath, const ConsultationReportData& report,
                                    QString* errorMessage) {
    ConsultationDocxBuilder builder(report);
    return DocxPackage(builder.build()).save(filePath, errorMessage);
}

bool exportBiannualReportToDocx(const QString& filePath, const PeriodReportData& report,
                                QString* errorMessage) {
    BiannualDocxBuilder builder(report);
    return DocxPackage(builder.build()).save(filePath, errorMessage);
}

bool exportAnnualReportToDocx(const QString& filePath, const PeriodReportData& report,
                              QString* errorMessage) {
    AnnualDocxBuilder builder(report);
    return DocxPackage(builder.build()).save(filePath, errorMessage);
}

bool exportAntenatalReportToDocx(const QString& filePath, const AntenatalReportData& report,
                                 QString* errorMessage) {
    AntenatalDocxBuilder builder(report);
    return DocxPackage(builder.build()).save(filePath, errorMessage);
}

bool exportMchReportToDocx(const QString& filePath, const MchReportData& report,
                           QString* errorMessage) {
    MchDocxBuilder builder(report);
    return DocxPackage(builder.build()).save(filePath, errorMessage);
}
