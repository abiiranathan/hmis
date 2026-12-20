#include "antenatalreport.hpp"

#include <QDate>
#include <QLocale>
#include <QRegularExpression>
#include <QStringList>

namespace {

bool isYes(const QString& value) {
    const QString normalized = value.trimmed().toLower();
    return normalized == "yes" || normalized == "y" || normalized == "true" || normalized == "1" ||
           normalized == QStringLiteral("√");
}

bool isSyphilisTested(const QString& value) {
    const QString normalized = value.trimmed().toUpper();
    return !normalized.isEmpty() && !normalized.startsWith("NT") && normalized != "NOT TESTED";
}

bool isSyphilisPositive(const QString& value) {
    return value.contains("rx", Qt::CaseInsensitive) || value.contains("+ve", Qt::CaseInsensitive);
}

QString htmlEscaped(const QString& value) { return value.toHtmlEscaped(); }

QString displayOrDash(const QString& value) {
    const QString trimmed = value.trimmed();
    return trimmed.isEmpty() ? QStringLiteral("—") : trimmed;
}

}  // namespace

QString AntenatalReportData::periodLabel() const {
    if (year <= 0 || month < 1 || month > 12) {
        return {};
    }
    const QString monthName = QLocale(QLocale::English).monthName(month, QLocale::LongFormat);
    return QString("%1 %2").arg(monthName).arg(year);
}

AntenatalReportData buildAntenatalReport(const AntenatalData& records, int year, int month) {
    AntenatalReportData report;
    report.year = year;
    report.month = month;
    report.records = records;
    report.totalAncVisits = static_cast<int>(records.size());

    static const QRegularExpression artRegex(QStringLiteral("\\w{3}/\\w{3}/\\w{3}"));

    for (const AntenatalVisit& visit : records) {
        const int ancVisitNumber = visit.ancVisit.trimmed().toInt();
        if (ancVisitNumber == 1) {
            report.anc1stVisitCount++;
        }
        if (ancVisitNumber >= 4) {
            report.anc4PlusVisitCount++;
        }

        const QString referral = visit.referralStatus.trimmed().toUpper();
        if (referral == "REF IN" || referral == "C/REF") {
            report.referralsToUnit++;
        } else if (referral == "REF OUT") {
            report.referralsFromUnit++;
        }

        const QString ipt = visit.iptDose.trimmed().toUpper();
        if (ipt == "1" || ipt == "2" || ipt == "IPT1" || ipt == "IPT2") {
            report.ipt1AndIpt2Doses++;
        }

        if (ancVisitNumber == 1 && isYes(visit.iron) && isYes(visit.folicAcid)) {
            report.ironFolicAcidOnAnc1stVisit++;
        }

        if (isYes(visit.freeLlin)) {
            report.freeItnsDuringAnc++;
        }

        if (isSyphilisTested(visit.syphilis)) {
            report.syphilisTested++;
            if (isSyphilisPositive(visit.syphilis)) {
                report.syphilisPositive++;
            }
        }

        const QString pmtct = visit.pmtctCode.trimmed().toUpper();
        if (pmtct.startsWith("T")) {
            report.hivTested++;
        }
        if (pmtct.startsWith("TRR")) {
            report.hivPositive++;
            if (ancVisitNumber == 1 && (pmtct == "TRRK" || pmtct == "TRRD")) {
                report.hivPositiveKnewStatusBeforeAnc1++;
            }
        }

        if (artRegex.match(visit.art).hasMatch()) {
            report.givenArvsProphylaxis++;
        }
    }

    return report;
}

QList<AntenatalIndicator> antenatalIndicators(const AntenatalReportData& report) {
    return {
        {.label = QStringLiteral("Number of ANC 1st visit"), .count = report.anc1stVisitCount},
        {.label = QStringLiteral("Number of ANC 4+ visits"), .count = report.anc4PlusVisitCount},
        {.label = QStringLiteral("Total ANC visits"), .count = report.totalAncVisits},
        {.label = QStringLiteral("Number of referrals to unit"), .count = report.referralsToUnit},
        {.label = QStringLiteral("Mothers given IPT1 and IPT2 doses"),
         .count = report.ipt1AndIpt2Doses},
        {.label = QStringLiteral("Mothers given iron/folic acid on ANC 1st visit"),
         .count = report.ironFolicAcidOnAnc1stVisit},
        {.label = QStringLiteral("Mothers receiving free ITNs during ANC"),
         .count = report.freeItnsDuringAnc},
        {.label = QStringLiteral("Pregnant women tested for syphilis"),
         .count = report.syphilisTested},
        {.label = QStringLiteral("Pregnant women tested positive for syphilis"),
         .count = report.syphilisPositive},
        {.label = QStringLiteral("Pregnant women tested for HIV"), .count = report.hivTested},
        {.label = QStringLiteral("Pregnant women tested positive for HIV"),
         .count = report.hivPositive},
        {.label = QStringLiteral("Mothers who knew HIV status before 1st ANC"),
         .count = report.hivPositiveKnewStatusBeforeAnc1},
        {.label = QStringLiteral("Mothers given ARV prophylaxis"),
         .count = report.givenArvsProphylaxis},
    };
}

QString antenatalReportHtml(const AntenatalReportData& report) {
    QString html;
    html +=
        "<html><head><style>"
        "body { font-family: Arial, sans-serif; font-size: 9pt; color: #1f2937; }"
        "h1 { font-size: 16pt; color: #0f766e; margin: 0 0 2px 0; }"
        "h2 { font-size: 11pt; color: #115e59; margin: 14px 0 5px 0; }"
        ".subtitle { font-size: 10pt; color: #475569; margin: 0 0 10px 0; }"
        ".summary { background-color: #f0fdfa; padding: 6px 8px; margin: 6px 0 10px 0; }"
        ".note { font-size: 8pt; color: #64748b; }"
        "th { background-color: #e7e6e6; font-weight: bold; text-align: center; }"
        ".num { text-align: center; }"
        "</style></head><body>";

    html += "<h1>ANTENATAL CARE REPORT</h1>";
    html += "<p class=\"subtitle\">Reporting month: " + htmlEscaped(report.periodLabel()) + "</p>";

    const QList<AntenatalIndicator> indicators = antenatalIndicators(report);
    const int totalVisits = report.totalAncVisits;
    const auto share = [totalVisits](int value) {
        if (totalVisits <= 0) {
            return QStringLiteral("0.0%");
        }
        return QString::number(100.0 * value / totalVisits, 'f', 1) + "%";
    };

    html += "<p class=\"summary\"><b>Total ANC visits recorded this month:</b> " +
            QString::number(totalVisits) + " &nbsp; | &nbsp; <b>Syphilis testing coverage:</b> " +
            share(report.syphilisTested) + " &nbsp; | &nbsp; <b>HIV testing coverage:</b> " +
            share(report.hivTested) + "</p>";

    html += "<h2>ANC Indicators</h2>";
    html += R"(<table border="1" cellspacing="0" cellpadding="4" width="100%">)";
    html += "<tr><th>Reporting Indicator / Parameter</th><th>Count</th></tr>";
    for (const AntenatalIndicator& indicator : indicators) {
        const bool totalRow = indicator.label == QStringLiteral("Total ANC visits");
        html += totalRow ? "<tr bgcolor=\"#f2f2f2\">" : "<tr>";
        html += "<td>" + htmlEscaped(indicator.label) + "</td>";
        html += "<td class=\"num\"><b>" + QString::number(indicator.count) + "</b></td>";
        html += "</tr>";
    }
    html += "</table>";

    html += "<h2>ANC Register — " + htmlEscaped(report.periodLabel()) + "</h2>";
    if (report.records.isEmpty()) {
        html += "<p>No antenatal care records were recorded for this month.</p>";
    } else {
        html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
        html +=
            "<tr><th>Date</th><th>Serial No</th><th>Client No</th><th>ANC Visit</th>"
            "<th>Referral</th><th>IPT Dose</th><th>Iron</th><th>Folic Acid</th>"
            "<th>Free LLIN</th><th>Syphilis</th><th>PMTCT</th><th>ART Regimen</th></tr>";
        for (const AntenatalVisit& visit : report.records) {
            html += "<tr>";
            html += "<td>" + htmlEscaped(displayOrDash(visit.dateRecorded)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.serialNo)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.clientNo)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.ancVisit)) + "</td>";
            html += "<td>" + htmlEscaped(displayOrDash(visit.referralStatus)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.iptDose)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.iron)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.folicAcid)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.freeLlin)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.syphilis)) + "</td>";
            html += "<td class=\"num\">" + htmlEscaped(displayOrDash(visit.pmtctCode)) + "</td>";
            html += "<td>" + htmlEscaped(displayOrDash(visit.art)) + "</td>";
            html += "</tr>";
        }
        html += "</table>";
    }

    html += "<p class=\"note\">Generated by HMIS on " +
            htmlEscaped(QDate::currentDate().toString(QStringLiteral("d MMMM yyyy"))) + ".</p>";
    html += "</body></html>";
    return html;
}
