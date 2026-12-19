#include "reporthtml.hpp"

#include <QDate>
#include <QLocale>
#include <QStringList>
#include <algorithm>
#include <functional>

namespace {

QString escaped(const QString& text) {
    return text.toHtmlEscaped();
}

QString padded(int value) {
    return QString("%1").arg(value, 2, 10, QChar('0'));
}

QString number(int value) {
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(value);
}

QString percent(int numerator, int denominator) {
    if (denominator == 0) {
        return "0.0%";
    }
    return QString::number(100.0 * numerator / denominator, 'f', 1) + "%";
}

QString monthName(int month) {
    return QLocale(QLocale::English).monthName(month, QLocale::LongFormat);
}

QString shortMonthName(int month) {
    return QLocale(QLocale::English).monthName(month, QLocale::ShortFormat);
}

QString css() {
    return "<style>"
           "body { font-family: Arial, sans-serif; font-size: 10pt; color: #111; }"
           ".title { text-align: center; font-weight: bold; font-size: 14pt; "
           "text-decoration: underline; margin: 0 0 4px 0; }"
           ".subtitle { text-align: center; font-size: 11pt; margin: 0 0 10px 0; }"
           "h3 { font-size: 13pt; margin: 16px 0 4px 0; }"
           "h4 { font-size: 11pt; margin: 10px 0 3px 0; }"
           "p { margin: 3px 0 7px 0; }"
           "table { border-collapse: collapse; width: 100%; margin: 4px 0 12px 0; }"
           "th, td { border: 1px solid #333; padding: 3px 5px; vertical-align: middle; }"
           "th { background-color: #e7e6e6; text-align: center; }"
           ".num { text-align: center; white-space: nowrap; }"
           ".ailments th, .ailments td { padding: 2px 3px; font-size: 9pt; }"
           ".wide { font-size: 8pt; width: auto; }"
           ".wide th, .wide td { padding: 2px 3px; white-space: nowrap; }"
           ".group td { background-color: #f2f2f2; font-weight: bold; }"
           ".note { font-size: 9pt; color: #333; }"
           "</style>";
}

QString attendanceTableHtml(const ConsultationReportData& report) {
    const QStringList labels = ConsultationReportData::ageGroupLabels();
    QString html;
    html += "<table>";
    html += "<tr><th rowspan=\"2\">PARTICULARS</th><th colspan=\"7\">NUMBERS</th></tr>";
    html += "<tr><th>TOTAL</th>";
    for (const QString& label : labels) {
        html += "<th>" + escaped(label) + "</th>";
    }
    html += "</tr>";
    html += "<tr><td><b>TOTAL ATTENDANCE</b></td><td class=\"num\" colspan=\"7\"><b>" +
            number(report.attendance.total) + "</b></td></tr>";

    auto appendSexRow = [&](const QString& sex, int total, std::size_t sexIndex) {
        html += "<tr><td><b>" + sex + "</b></td><td class=\"num\"><b>" + number(total) +
                "</b></td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            html += "<td class=\"num\">" +
                    padded(report.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]) +
                    "</td>";
        }
        html += "</tr>";
    };
    appendSexRow("MALE", report.attendance.bySex.maleTotal(), 0);
    appendSexRow("FEMALE", report.attendance.bySex.femaleTotal(), 1);
    html += "</table>";
    return html;
}

QString selectedCasesTableHtml(const ConsultationReportData& report) {
    QString html = "<table><tr><th></th><th>NUMBER REGISTERED</th></tr>";
    for (const SelectedCaseRow& row : report.selectedCases) {
        html += "<tr><td>" + escaped(row.label) + "</td><td class=\"num\">" + padded(row.count) +
                "</td></tr>";
    }
    html += "</table>";
    return html;
}

QString ailmentsTableHtml(const ConsultationReportData& report) {
    const QStringList shortLabels = ConsultationReportData::ageGroupShortLabels();
    QString html = "<table class=\"ailments\"><tr><th></th><th>AILMENT</th>";
    for (const QString& label : shortLabels) {
        html += "<th colspan=\"2\">" + escaped(label) + "</th>";
    }
    html += "</tr><tr><th></th><th></th>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        html += "<th>M</th><th>F</th>";
    }
    html += "</tr>";
    for (int rowIndex = 0; rowIndex < report.ailments.size(); ++rowIndex) {
        const AilmentRow& row = report.ailments[rowIndex];
        html += "<tr><td class=\"num\">" + QString::number(rowIndex + 1) + "</td><td><b>" +
                escaped(row.label) + "</b></td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            html += "<td class=\"num\">" +
                    padded(row.counts.counts[static_cast<std::size_t>(age)][0]) + "</td>";
            html += "<td class=\"num\">" +
                    padded(row.counts.counts[static_cast<std::size_t>(age)][1]) + "</td>";
        }
        html += "</tr>";
    }
    html += "</table>";
    return html;
}

QString referralsTableHtml(const ReferralReport& referrals) {
    const QStringList labels = ConsultationReportData::ageGroupLabels();
    QString html = "<table><tr><th>REFERRED TO</th><th>TOTAL</th><th>MALE</th><th>FEMALE</th>";
    for (const QString& label : labels) {
        html += "<th>" + escaped(label) + "</th>";
    }
    html += "</tr>";

    if (referrals.byDestination.isEmpty()) {
        html += "<tr><td colspan=\"10\" class=\"num\">No referrals recorded for this period.</td></tr>";
    } else {
        for (const ReferralDestinationRow& row : referrals.byDestination) {
            html += "<tr><td>" + escaped(row.destination) + "</td><td class=\"num\">" +
                    number(row.counts.total()) + "</td><td class=\"num\">" +
                    number(row.counts.maleTotal()) + "</td><td class=\"num\">" +
                    number(row.counts.femaleTotal()) + "</td>";
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                const int ageTotal = row.counts.counts[static_cast<std::size_t>(age)][0] +
                                     row.counts.counts[static_cast<std::size_t>(age)][1];
                html += "<td class=\"num\">" + padded(ageTotal) + "</td>";
            }
            html += "</tr>";
        }
    }

    html += "<tr><td><b>TOTAL</b></td><td class=\"num\"><b>" + number(referrals.total()) +
            "</b></td><td class=\"num\"><b>" + number(referrals.maleTotal()) +
            "</b></td><td class=\"num\"><b>" + number(referrals.femaleTotal()) + "</b></td>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int ageTotal = referrals.counts.counts[static_cast<std::size_t>(age)][0] +
                             referrals.counts.counts[static_cast<std::size_t>(age)][1];
        html += "<td class=\"num\"><b>" + padded(ageTotal) + "</b></td>";
    }
    html += "</tr></table>";
    return html;
}

QString standardReportBody(const ConsultationReportData& report, const QString& titleLine,
                           const QString& subtitleLine) {
    QString html = "<html><head>" + css() + "</head><body>";
    html += "<p class=\"title\">" + escaped(titleLine) + "</p>";
    if (!subtitleLine.isEmpty()) {
        html += "<p class=\"subtitle\">" + escaped(subtitleLine) + "</p>";
    }
    html += "<h3>ATTENDANCE</h3>" + attendanceTableHtml(report);
    html += "<h3>REFERRALS</h3>" + referralsTableHtml(report.referrals);
    html += "<h3>TOTAL NUMBER OF SELECTED CASES</h3>" + selectedCasesTableHtml(report);
    html += "<h3>AILMENTS/ CASES DIAGNOSED</h3>" + ailmentsTableHtml(report);
    html += "</body></html>";
    return html;
}

QStringList annualSelectedLabels() {
    return {"Children 0–5 years served",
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
}

QStringList annualAilmentLabels() {
    return {"Fevers",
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
}

QString selectedValueHtml(int index, const ConsultationReportData& monthReport) {
    if (index < monthReport.selectedCases.size()) {
        return number(monthReport.selectedCases[index].count);
    }
    return "0";
}

}  // namespace

QString consultationReportHtml(const ConsultationReportData& report) {
    return standardReportBody(report, "CONSULTATION DEPARTMENT",
                              "REPORT FOR THE MONTH ENDING " + report.periodEndingText());
}

QString biannualReportHtml(const PeriodReportData& report) {
    // Standard consultation-style layout, with the period in the subtitle.
    QString html = "<html><head>" + css() + "</head><body>";
    html += "<p class=\"title\">CONSULTATION DEPARTMENT</p>";
    html += "<p class=\"title\">" + escaped(report.reportTitle()) + "</p>";
    html += "<p class=\"subtitle\">" + escaped(report.periodLabel()) + "</p>";
    html += "<h3>ATTENDANCE</h3>" + attendanceTableHtml(report.aggregate);
    html += "<h3>REFERRALS</h3>" + referralsTableHtml(report.aggregate.referrals);
    html += "<h3>TOTAL NUMBER OF SELECTED CASES</h3>" +
            selectedCasesTableHtml(report.aggregate);
    html += "<h3>AILMENTS/ CASES DIAGNOSED</h3>" + ailmentsTableHtml(report.aggregate);
    html += "</body></html>";
    return html;
}

QString annualReportHtml(const PeriodReportData& report) {
    const ConsultationReportData& agg = report.aggregate;
    const int months                   = report.monthCount();
    const QString period               = report.periodLabel();
    const QString prepared             = QDate::currentDate().toString("d MMMM yyyy");
    const QStringList selectedLabels   = annualSelectedLabels();
    const QStringList ailmentLabels    = annualAilmentLabels();
    const QStringList ageLabels        = ConsultationReportData::ageGroupLabels();

    QString html = "<html><head>" + css() + "</head><body>";
    html += "<p class=\"title\">MEDICAL DEPARTMENT</p>";
    html += "<p class=\"title\">" + escaped(report.reportTitle()) + "</p>";
    html += "<p class=\"subtitle\">" + escaped(period) + "   |   Prepared " + escaped(prepared) +
            "</p>";
    html += "<p>This report brings together the " + number(months) +
            " monthly Consultation Department statistics for " + escaped(period) + ".</p>";

    // The year at a glance.
    int peakMonth = 0;
    int peakCount = -1;
    int lowMonth  = 0;
    int lowCount  = -1;
    for (const ConsultationReportData& monthReport : report.monthly) {
        if (monthReport.attendance.total > peakCount) {
            peakCount = monthReport.attendance.total;
            peakMonth = monthReport.month;
        }
        if (lowCount < 0 || monthReport.attendance.total < lowCount) {
            lowCount = monthReport.attendance.total;
            lowMonth = monthReport.month;
        }
    }
    html += "<h3>The year at a glance</h3>";
    html += "<p><b>Attendance.</b> There were " + number(agg.attendance.total) + " attendances in " +
            number(months) + " months, about " +
            number(months > 0 ? agg.attendance.total / months : 0) + " a month, ranging from " +
            number(lowCount < 0 ? 0 : lowCount) + " in " + monthName(lowMonth) + " to " +
            number(peakCount < 0 ? 0 : peakCount) + " in " + monthName(peakMonth) +
            ". Female clients made up " + percent(agg.attendance.bySex.femaleTotal(),
                                                    agg.attendance.total) +
            " of attendance.</p>";

    QStringList childSummary;
    for (int idx : {4, 3, 5, 2, 1}) {
        if (idx < agg.selectedCases.size()) {
            childSummary << selectedLabels[idx] + " (" + number(agg.selectedCases[idx].count) + ")";
        }
    }
    html += "<p><b>Selected cases.</b> " + escaped(childSummary.join(", ")) +
            " are the recorded child conditions. Children served totalled " +
            number(agg.selectedCases.isEmpty() ? 0 : agg.selectedCases[0].count) + ".</p>";

    QList<int> ailmentOrder;
    for (int i = 0; i < agg.ailments.size(); ++i) {
        ailmentOrder << i;
    }
    std::sort(ailmentOrder.begin(), ailmentOrder.end(), [&](int a, int b) {
        return agg.ailments[a].counts.total() > agg.ailments[b].counts.total();
    });
    QStringList topAilments;
    for (int i = 0; i < qMin(4, ailmentOrder.size()); ++i) {
        const int idx = ailmentOrder[i];
        topAilments << ailmentLabels[idx] + " (" + number(agg.ailments[idx].counts.total()) + ")";
    }
    const int allAilments = [&]() {
        int total = 0;
        for (const AilmentRow& row : agg.ailments) {
            total += row.counts.total();
        }
        return total;
    }();
    html += "<p><b>Ailments.</b> " + escaped(topAilments.join(", ")) +
            " account for the largest share of the " + number(allAilments) +
            " recorded line items. Referrals recorded in the period: " +
            number(agg.referrals.total()) + ".</p>";

    // 1. Attendance.
    html += "<h3>1. Attendance</h3>";
    html += "<h4>Table 1. Monthly attendance by sex and age group, " + escaped(period) + "</h4>";
    html += "<table class=\"wide\"><tr><th>Month</th><th>Total</th><th>Male</th><th>Female</th>"
            "<th>Female share</th>";
    for (const QString& label : ageLabels) {
        html += "<th>" + escaped(label) + "</th>";
    }
    html += "</tr>";
    for (const ConsultationReportData& m : report.monthly) {
        html += "<tr><td>" + escaped(monthName(m.month)) + "</td><td class=\"num\">" +
                number(m.attendance.total) + "</td><td class=\"num\">" +
                number(m.attendance.bySex.maleTotal()) + "</td><td class=\"num\">" +
                number(m.attendance.bySex.femaleTotal()) + "</td><td class=\"num\">" +
                percent(m.attendance.bySex.femaleTotal(), m.attendance.total) + "</td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            const int total = m.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                              m.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
            html += "<td class=\"num\">" + number(total) + "</td>";
        }
        html += "</tr>";
    }
    html += "<tr><td><b>Total</b></td><td class=\"num\"><b>" + number(agg.attendance.total) +
            "</b></td><td class=\"num\"><b>" + number(agg.attendance.bySex.maleTotal()) +
            "</b></td><td class=\"num\"><b>" + number(agg.attendance.bySex.femaleTotal()) +
            "</b></td><td class=\"num\"><b>" +
            percent(agg.attendance.bySex.femaleTotal(), agg.attendance.total) + "</b></td>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int total = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                          agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
        html += "<td class=\"num\"><b>" + number(total) + "</b></td>";
    }
    html += "</tr></table>";

    html += "<h4>1.1 Age and sex profile</h4>";
    html += "<h4>Table 2. Annual attendance by sex and age group, " + escaped(period) + "</h4>";
    html += "<table><tr><th>Sex</th>";
    for (const QString& label : ageLabels) {
        html += "<th>" + escaped(label) + "</th>";
    }
    html += "<th>Total</th><th>Share of total</th></tr>";
    auto appendSexProfile = [&](const QString& sex, std::size_t sexIndex) {
        html += "<tr><td><b>" + sex + "</b></td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            html += "<td class=\"num\">" +
                    number(agg.attendance.bySex.counts[static_cast<std::size_t>(age)][sexIndex]) +
                    "</td>";
        }
        const int total = sexIndex == 0 ? agg.attendance.bySex.maleTotal()
                                        : agg.attendance.bySex.femaleTotal();
        html += "<td class=\"num\">" + number(total) + "</td><td class=\"num\">" +
                percent(total, agg.attendance.total) + "</td></tr>";
    };
    appendSexProfile("Male", 0);
    appendSexProfile("Female", 1);
    html += "<tr><td><b>Total</b></td>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int total = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0] +
                          agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
        html += "<td class=\"num\">" + number(total) + "</td>";
    }
    html += "<td class=\"num\">" + number(agg.attendance.total) +
            "</td><td class=\"num\">100.0%</td></tr><tr><td><b>Female share</b></td>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        const int male   = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][0];
        const int female = agg.attendance.bySex.counts[static_cast<std::size_t>(age)][1];
        html += "<td class=\"num\">" + percent(female, male + female) + "</td>";
    }
    html += "<td class=\"num\">" + percent(agg.attendance.bySex.femaleTotal(),
                                           agg.attendance.total) +
            "</td><td class=\"num\">—</td></tr></table>";

    // 2. Selected cases.
    html += "<h3>2. Selected cases</h3>";
    html += "<p>The selected-case table tracks 14 indicators: children served, five childhood "
            "conditions, two adult conditions, three cervical cancer indicators and three "
            "mortality indicators.</p>";
    html += "<h4>Table 3. Monthly selected cases and annual totals, " + escaped(period) + "</h4>";
    html += "<table class=\"wide\"><tr><th>Indicator</th>";
    for (const ConsultationReportData& m : report.monthly) {
        html += "<th>" + shortMonthName(m.month) + "</th>";
    }
    html += "<th>Total</th><th>Monthly average</th></tr>";

    auto appendSelectedRow = [&](int idx) {
        const QString label = idx >= 0 && idx < selectedLabels.size() ? selectedLabels[idx]
                                                                      : QString();
        int rowTotal        = 0;
        html += "<tr><td>" + escaped(label) + "</td>";
        for (const ConsultationReportData& m : report.monthly) {
            const int value = idx >= 0 && idx < m.selectedCases.size()
                                  ? m.selectedCases[idx].count
                                  : 0;
            rowTotal += value;
            html += "<td class=\"num\">" + number(value) + "</td>";
        }
        const double average = months > 0 ? static_cast<double>(rowTotal) / months : 0.0;
        html += "<td class=\"num\"><b>" + number(rowTotal) + "</b></td><td class=\"num\">" +
                QString::number(average, 'f', 1) + "</td></tr>";
    };
    auto appendGroupHeader = [&](const QString& title) {
        html += "<tr class=\"group\"><td colspan=\"" + QString::number(months + 3) + "\">" +
                escaped(title) + "</td></tr>";
    };

    appendGroupHeader("CHILD HEALTH (0–5 YEARS)");
    for (int idx = 0; idx <= 5; ++idx) {
        appendSelectedRow(idx);
    }
    // Total of the five child conditions (indices 1..5).
    {
        int rowTotal = 0;
        html += "<tr><td><b>Total, five child conditions</b></td>";
        for (const ConsultationReportData& m : report.monthly) {
            int value = 0;
            for (int idx = 1; idx <= 5 && idx < m.selectedCases.size(); ++idx) {
                value += m.selectedCases[idx].count;
            }
            rowTotal += value;
            html += "<td class=\"num\">" + number(value) + "</td>";
        }
        const double average = months > 0 ? static_cast<double>(rowTotal) / months : 0.0;
        html += "<td class=\"num\"><b>" + number(rowTotal) + "</b></td><td class=\"num\">" +
                QString::number(average, 'f', 1) + "</td></tr>";
    }
    appendGroupHeader("ADULT HEALTH");
    appendSelectedRow(6);
    appendSelectedRow(7);
    appendGroupHeader("CERVICAL CANCER");
    appendSelectedRow(8);
    appendSelectedRow(9);
    appendSelectedRow(10);
    appendGroupHeader("MORTALITY");
    appendSelectedRow(11);
    appendSelectedRow(12);
    appendSelectedRow(13);
    html += "</table>";

    // 3. Ailments.
    html += "<h3>3. Ailments and cases diagnosed</h3>";
    html += "<p>The ailment table records 15 line items a month by age group and sex, giving " +
            number(allAilments) + " line items over " + number(months) + " months.</p>";
    html += "<h4>Key findings</h4>";
    if (!ailmentOrder.isEmpty()) {
        QStringList topLines;
        for (int i = 0; i < qMin(4, ailmentOrder.size()); ++i) {
            const int idx = ailmentOrder[i];
            topLines << ailmentLabels[idx] + " (" + number(agg.ailments[idx].counts.total()) +
                            "; " + percent(agg.ailments[idx].counts.total(), allAilments) + ")";
        }
        html += "<p><b>Top line items.</b> " + escaped(topLines.join(", ")) + ".</p>";
    }
    html += "<h4>3.1 Annual and monthly ailment line items</h4>";
    html += "<h4>Table 4. Ailment/case line items by age and sex, and by month, " +
            escaped(period) + "</h4>";
    html += "<table class=\"wide\"><tr><th rowspan=\"2\">Ailment</th>";
    for (const QString& label : ageLabels) {
        html += "<th colspan=\"2\">" + escaped(label) + "</th>";
    }
    html += "<th rowspan=\"2\">Annual total</th>";
    for (const ConsultationReportData& m : report.monthly) {
        html += "<th rowspan=\"2\">" + shortMonthName(m.month) + "</th>";
    }
    html += "<th rowspan=\"2\">Share</th></tr><tr>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        html += "<th>M</th><th>F</th>";
    }
    html += "</tr>";

    for (int rowIndex = 0; rowIndex < agg.ailments.size(); ++rowIndex) {
        const AilmentRow& row = agg.ailments[rowIndex];
        html += "<tr><td><b>" + escaped(ailmentLabels[rowIndex]) + "</b></td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            html += "<td class=\"num\">" +
                    number(row.counts.counts[static_cast<std::size_t>(age)][0]) + "</td>";
            html += "<td class=\"num\">" +
                    number(row.counts.counts[static_cast<std::size_t>(age)][1]) + "</td>";
        }
        html += "<td class=\"num\"><b>" + number(row.counts.total()) + "</b></td>";
        for (const ConsultationReportData& m : report.monthly) {
            const int value = rowIndex < m.ailments.size() ? m.ailments[rowIndex].counts.total()
                                                           : 0;
            html += "<td class=\"num\">" + number(value) + "</td>";
        }
        html += "<td class=\"num\">" + percent(row.counts.total(), allAilments) +
                "</td></tr>";
    }
    // All ailments.
    html += "<tr><td><b>All ailments</b></td>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        int male   = 0;
        int female = 0;
        for (const AilmentRow& row : agg.ailments) {
            male += row.counts.counts[static_cast<std::size_t>(age)][0];
            female += row.counts.counts[static_cast<std::size_t>(age)][1];
        }
        html += "<td class=\"num\"><b>" + number(male) + "</b></td>";
        html += "<td class=\"num\"><b>" + number(female) + "</b></td>";
    }
    html += "<td class=\"num\"><b>" + number(allAilments) + "</b></td>";
    for (const ConsultationReportData& m : report.monthly) {
        int value = 0;
        for (const AilmentRow& row : m.ailments) {
            value += row.counts.total();
        }
        html += "<td class=\"num\"><b>" + number(value) + "</b></td>";
    }
    html += "<td class=\"num\"><b>100.0%</b></td></tr></table>";

    // 4. Reattendances, referrals and deworming.
    html += "<h3>4. Reattendances, referrals and deworming</h3>";
    html += "<h4>4.1 Reattendances and referrals</h4>";
    html += "<h4>Table 5. Reported reattendances and referrals by month, age group and sex, " +
            QString::number(report.year) + "</h4>";
    html += "<table class=\"wide\"><tr><th rowspan=\"2\">Month</th>";
    for (const QString& label : ageLabels) {
        html += "<th colspan=\"2\">" + escaped(label) + "</th>";
    }
    html += "<th rowspan=\"2\">Total</th></tr><tr>";
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        html += "<th>M</th><th>F</th>";
    }
    html += "</tr>";

    auto appendReattendancesOrReferrals = [&](const QString& groupName,
                                              const std::function<const AgeSexMatrix&(
                                                  const ConsultationReportData&)>& matrixGetter) {
        int reportedMonths = 0;
        for (const ConsultationReportData& m : report.monthly) {
            if (matrixGetter(m).total() > 0) {
                reportedMonths++;
            }
        }
        html += "<tr class=\"group\"><td colspan=\"14\">" + escaped(groupName) + " (" +
                QString::number(reportedMonths) + " of " + QString::number(months) +
                " months reported)</td></tr>";
        for (const ConsultationReportData& m : report.monthly) {
            const AgeSexMatrix& matrix = matrixGetter(m);
            if (matrix.total() == 0) {
                continue;
            }
            html += "<tr><td>" + escaped(monthName(m.month)) + "</td>";
            for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
                html += "<td class=\"num\">" +
                        number(matrix.counts[static_cast<std::size_t>(age)][0]) + "</td>";
                html += "<td class=\"num\">" +
                        number(matrix.counts[static_cast<std::size_t>(age)][1]) + "</td>";
            }
            html += "<td class=\"num\"><b>" + number(matrix.total()) + "</b></td></tr>";
        }
        const AgeSexMatrix& totalMatrix = matrixGetter(agg);
        html += "<tr><td><b>Reported total</b></td>";
        for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
            html += "<td class=\"num\"><b>" +
                    number(totalMatrix.counts[static_cast<std::size_t>(age)][0]) + "</b></td>";
            html += "<td class=\"num\"><b>" +
                    number(totalMatrix.counts[static_cast<std::size_t>(age)][1]) + "</b></td>";
        }
        html += "<td class=\"num\"><b>" + number(totalMatrix.total()) + "</b></td></tr>";
    };

    appendReattendancesOrReferrals(
        "REATTENDANCES", [](const ConsultationReportData& data) -> const AgeSexMatrix& {
            return data.reattendances;
        });
    appendReattendancesOrReferrals(
        "REFERRALS", [](const ConsultationReportData& data) -> const AgeSexMatrix& {
            return data.referrals.counts;
        });
    html += "</table>";

    html += "<h4>Referrals by destination, " + escaped(period) + "</h4>";
    html += referralsTableHtml(agg.referrals);

    html += "<h4>4.2 Deworming</h4>";
    html += "<p class=\"note\">Deworming activity is not recorded in the HMIS database.</p>";

    html += "</body></html>";
    return html;
}
