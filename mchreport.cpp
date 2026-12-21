#include "mchreport.hpp"

#include <QDate>
#include <QJsonArray>
#include <QJsonValue>
#include <QLocale>
#include <QStringList>

namespace {

int mchAgeGroupIndex(int age) {
    if (age <= 0) {
        return -1;
    }
    if (age <= 15) {
        return 0;
    }
    if (age <= 19) {
        return 1;
    }
    if (age <= 24) {
        return 2;
    }
    if (age <= 49) {
        return 3;
    }
    return 4;
}

QString paddedCount(int value) { return QString("%1").arg(value, 2, 10, QChar('0')); }

QString htmlEscaped(const QString& value) { return value.toHtmlEscaped(); }

QString htmlParagraphs(const QString& value) {
    QString result;
    const QStringList lines = value.split('\n');
    for (const QString& line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        result += "<p>" + htmlEscaped(trimmed) + "</p>";
    }
    return result;
}

int arrayTotal(const MchAgeCounts& values) {
    int total = 0;
    for (const int value : values) {
        total += value;
    }
    return total;
}

QJsonObject sexCountToJson(const MchSexCount& count) {
    QJsonObject object;
    object.insert(QStringLiteral("male"), count.male);
    object.insert(QStringLiteral("female"), count.female);
    return object;
}

MchSexCount sexCountFromJson(const QJsonValue& value) {
    const QJsonObject object = value.toObject();
    return {.male = object.value(QStringLiteral("male")).toInt(),
            .female = object.value(QStringLiteral("female")).toInt()};
}

QJsonArray ageCountsToJson(const MchAgeCounts& counts) {
    QJsonArray array;
    for (const int count : counts) {
        array.append(count);
    }
    return array;
}

MchAgeCounts ageCountsFromJson(const QJsonValue& value) {
    MchAgeCounts counts{};
    const QJsonArray array = value.toArray();
    for (int i = 0; i < kMchAgeGroupCount && i < array.size(); ++i) {
        counts[static_cast<std::size_t>(i)] = array.at(i).toInt();
    }
    return counts;
}

QJsonObject screeningRowToJson(const MchScreeningRow& row) {
    QJsonObject object;
    object.insert(QStringLiteral("static"), row.stat);
    object.insert(QStringLiteral("outreach"), row.outreach);
    object.insert(QStringLiteral("positive"), row.positive);
    return object;
}

MchScreeningRow screeningRowFromJson(const QJsonValue& value) {
    const QJsonObject object = value.toObject();
    return {.stat = object.value(QStringLiteral("static")).toInt(),
            .outreach = object.value(QStringLiteral("outreach")).toInt(),
            .positive = object.value(QStringLiteral("positive")).toInt()};
}

}  // namespace

int MchFamilyPlanning::totalServed() const {
    return emergencyContraceptives + combinedOral + injections3Month + implants3Year +
           implants5Year + iuds;
}

int MchMaternity::deliveredTotal() const { return arrayTotal(deliveredByAge); }

QString MchReportData::periodLabel() const {
    if (year <= 0 || month < 1 || month > 12) {
        return {};
    }
    const QString monthName = QLocale(QLocale::English).monthName(month, QLocale::LongFormat);
    return QString("%1 %2").arg(monthName).arg(year);
}

QStringList mchAgeGroupLabels() {
    return {QStringLiteral("<15 yrs."), QStringLiteral("16 -19 yrs."),
            QStringLiteral("20 -24 yrs."), QStringLiteral("25 -49 yrs."),
            QStringLiteral(">50 yrs.")};
}

QStringList mchYccAgeGroupLabels() {
    return {QStringLiteral("0 -5 wks"),    QStringLiteral("6 -9 wks"),
            QStringLiteral("10 -13 wks"),  QStringLiteral("14wks-5mths"),
            QStringLiteral("6-11mths"),    QStringLiteral("12-18mths"),
            QStringLiteral("2yrs-5yrs")};
}

QStringList mchImmunizationAntigenLabels() {
    return {QStringLiteral("BCG, OPV0"),
            QStringLiteral("OPV1, ROTA1, PCV1, IPV1, DPT1"),
            QStringLiteral("OPV2, ROTA2, PCV2, DPT2."),
            QStringLiteral("OPV3, ROTA3, PCV3, IPV2, DPT3."),
            QStringLiteral("YELLOW FEVER/MEASLES RUBELLA"),
            QStringLiteral("VITAMIN A")};
}

MchReportData buildMchReport(const MchReportData& input, const AntenatalData& ancRecords) {
    MchReportData report = input;
    report.anc = {};
    report.anc.total = static_cast<int>(ancRecords.size());

    for (const AntenatalVisit& visit : ancRecords) {
        const int visitNumber = visit.ancVisit.trimmed().toInt();
        switch (visitNumber) {
            case 1:
                report.anc.firstVisit++;
                break;
            case 2:
                report.anc.secondVisit++;
                break;
            case 3:
                report.anc.thirdVisit++;
                break;
            case 4:
                report.anc.fourthVisit++;
                break;
            default:
                if (visitNumber >= 5) {
                    report.anc.fifthPlusVisit++;
                }
                break;
        }

        const int ageIndex = mchAgeGroupIndex(visit.age);
        if (ageIndex >= 0) {
            report.anc.mothersByAge[static_cast<std::size_t>(ageIndex)]++;
        }
    }

    return report;
}

QJsonObject mchReportToJson(const MchReportData& report) {
    QJsonObject root;

    QJsonObject fp;
    fp.insert(QStringLiteral("emergencyContraceptives"),
              report.familyPlanning.emergencyContraceptives);
    fp.insert(QStringLiteral("combinedOral"), report.familyPlanning.combinedOral);
    fp.insert(QStringLiteral("injections3Month"), report.familyPlanning.injections3Month);
    fp.insert(QStringLiteral("implants3Year"), report.familyPlanning.implants3Year);
    fp.insert(QStringLiteral("implants5Year"), report.familyPlanning.implants5Year);
    fp.insert(QStringLiteral("iuds"), report.familyPlanning.iuds);
    fp.insert(QStringLiteral("iudRemovals"), report.familyPlanning.iudRemovals);
    fp.insert(QStringLiteral("implantRemovals"), report.familyPlanning.implantRemovals);
    fp.insert(QStringLiteral("clientsByAge"),
              ageCountsToJson(report.familyPlanning.clientsByAge));
    root.insert(QStringLiteral("familyPlanning"), fp);

    QJsonObject maternity;
    maternity.insert(QStringLiteral("admitted"), report.maternity.admitted);
    maternity.insert(QStringLiteral("referred"), report.maternity.referred);
    maternity.insert(QStringLiteral("deliveredByAge"),
                     ageCountsToJson(report.maternity.deliveredByAge));
    maternity.insert(QStringLiteral("referredCsection"), report.maternity.referredCsection);
    maternity.insert(QStringLiteral("referredComplications"),
                     report.maternity.referredComplications);
    maternity.insert(QStringLiteral("infantsReferred"), report.maternity.infantsReferred);
    maternity.insert(QStringLiteral("postnatalReturns"), report.maternity.postnatalReturns);
    maternity.insert(QStringLiteral("summary"), report.maternity.summary);
    maternity.insert(QStringLiteral("cases"), report.maternity.cases);
    root.insert(QStringLiteral("maternity"), maternity);

    QJsonObject screening;
    screening.insert(QStringLiteral("malaria"), screeningRowToJson(report.screening.malaria));
    screening.insert(QStringLiteral("uti"), screeningRowToJson(report.screening.uti));
    screening.insert(QStringLiteral("hiv"), screeningRowToJson(report.screening.hiv));
    screening.insert(QStringLiteral("anaemia"), screeningRowToJson(report.screening.anaemia));
    screening.insert(QStringLiteral("hivPositiveNewborns"),
                     screeningRowToJson(report.screening.hivPositiveNewborns));
    root.insert(QStringLiteral("screening"), screening);

    QJsonArray yccAttendance;
    for (const MchSexCount& count : report.yccAttendance) {
        yccAttendance.append(sexCountToJson(count));
    }
    root.insert(QStringLiteral("yccAttendance"), yccAttendance);

    QJsonArray immunization;
    for (const auto& row : report.immunization) {
        QJsonArray rowArray;
        for (const MchSexCount& count : row) {
            rowArray.append(sexCountToJson(count));
        }
        immunization.append(rowArray);
    }
    root.insert(QStringLiteral("immunization"), immunization);

    QJsonObject narratives;
    narratives.insert(QStringLiteral("intro"), report.narratives.intro);
    narratives.insert(QStringLiteral("familyPlanning"), report.narratives.familyPlanning);
    narratives.insert(QStringLiteral("antenatal"), report.narratives.antenatal);
    narratives.insert(QStringLiteral("ycc"), report.narratives.ycc);
    narratives.insert(QStringLiteral("homeVisit"), report.narratives.homeVisit);
    narratives.insert(QStringLiteral("closingRemarks"), report.narratives.closingRemarks);
    root.insert(QStringLiteral("narratives"), narratives);

    return root;
}

MchReportData mchReportFromJson(const QJsonObject& json) {
    MchReportData report;

    const QJsonObject fp = json.value(QStringLiteral("familyPlanning")).toObject();
    report.familyPlanning.emergencyContraceptives =
        fp.value(QStringLiteral("emergencyContraceptives")).toInt();
    report.familyPlanning.combinedOral = fp.value(QStringLiteral("combinedOral")).toInt();
    report.familyPlanning.injections3Month = fp.value(QStringLiteral("injections3Month")).toInt();
    report.familyPlanning.implants3Year = fp.value(QStringLiteral("implants3Year")).toInt();
    report.familyPlanning.implants5Year = fp.value(QStringLiteral("implants5Year")).toInt();
    report.familyPlanning.iuds = fp.value(QStringLiteral("iuds")).toInt();
    report.familyPlanning.iudRemovals = fp.value(QStringLiteral("iudRemovals")).toInt();
    report.familyPlanning.implantRemovals = fp.value(QStringLiteral("implantRemovals")).toInt();
    report.familyPlanning.clientsByAge =
        ageCountsFromJson(fp.value(QStringLiteral("clientsByAge")));

    const QJsonObject maternity = json.value(QStringLiteral("maternity")).toObject();
    report.maternity.admitted = maternity.value(QStringLiteral("admitted")).toInt();
    report.maternity.referred = maternity.value(QStringLiteral("referred")).toInt();
    report.maternity.deliveredByAge =
        ageCountsFromJson(maternity.value(QStringLiteral("deliveredByAge")));
    report.maternity.referredCsection =
        maternity.value(QStringLiteral("referredCsection")).toInt();
    report.maternity.referredComplications =
        maternity.value(QStringLiteral("referredComplications")).toInt();
    report.maternity.infantsReferred = maternity.value(QStringLiteral("infantsReferred")).toInt();
    report.maternity.postnatalReturns = maternity.value(QStringLiteral("postnatalReturns")).toInt();
    report.maternity.summary = maternity.value(QStringLiteral("summary")).toString();
    report.maternity.cases = maternity.value(QStringLiteral("cases")).toString();

    const QJsonObject screening = json.value(QStringLiteral("screening")).toObject();
    report.screening.malaria = screeningRowFromJson(screening.value(QStringLiteral("malaria")));
    report.screening.uti = screeningRowFromJson(screening.value(QStringLiteral("uti")));
    report.screening.hiv = screeningRowFromJson(screening.value(QStringLiteral("hiv")));
    report.screening.anaemia = screeningRowFromJson(screening.value(QStringLiteral("anaemia")));
    report.screening.hivPositiveNewborns =
        screeningRowFromJson(screening.value(QStringLiteral("hivPositiveNewborns")));

    const QJsonArray yccAttendance = json.value(QStringLiteral("yccAttendance")).toArray();
    for (int i = 0; i < kYccAgeGroupCount && i < yccAttendance.size(); ++i) {
        report.yccAttendance[static_cast<std::size_t>(i)] =
            sexCountFromJson(yccAttendance.at(i));
    }

    const QJsonArray immunization = json.value(QStringLiteral("immunization")).toArray();
    for (int age = 0; age < kYccAgeGroupCount && age < immunization.size(); ++age) {
        const QJsonArray row = immunization.at(age).toArray();
        for (int antigen = 0; antigen < kMchAntigenCount && antigen < row.size(); ++antigen) {
            report.immunization[static_cast<std::size_t>(age)]
                               [static_cast<std::size_t>(antigen)] =
                sexCountFromJson(row.at(antigen));
        }
    }

    const QJsonObject narratives = json.value(QStringLiteral("narratives")).toObject();
    report.narratives.intro = narratives.value(QStringLiteral("intro")).toString();
    report.narratives.familyPlanning =
        narratives.value(QStringLiteral("familyPlanning")).toString();
    report.narratives.antenatal = narratives.value(QStringLiteral("antenatal")).toString();
    report.narratives.ycc = narratives.value(QStringLiteral("ycc")).toString();
    report.narratives.homeVisit = narratives.value(QStringLiteral("homeVisit")).toString();
    report.narratives.closingRemarks =
        narratives.value(QStringLiteral("closingRemarks")).toString();

    return report;
}

QList<MchLabeledCount> mchFamilyPlanningRows(const MchReportData& report) {
    const MchFamilyPlanning& fp = report.familyPlanning;
    return {
        {.label = QStringLiteral("No. of emergency contraceptive users"),
         .count = fp.emergencyContraceptives},
        {.label = QStringLiteral("No. of Combined Oral Contraceptive users (COCs)"),
         .count = fp.combinedOral},
        {.label = QStringLiteral("No. of women 3 months injections"),
         .count = fp.injections3Month},
        {.label = QStringLiteral("No. of women 3 year implant (Implanon)"),
         .count = fp.implants3Year},
        {.label = QStringLiteral("No. of women 5 year implant (Jadella)"),
         .count = fp.implants5Year},
        {.label = QStringLiteral("No. of women on IUDs"), .count = fp.iuds},
        {.label = QStringLiteral("No. of IUD removals"), .count = fp.iudRemovals},
        {.label = QStringLiteral("No. of Implant removals(jadella)"),
         .count = fp.implantRemovals},
        {.label = QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED"), .count = fp.totalServed()},
    };
}

QList<MchLabeledCount> mchAntenatalRows(const MchReportData& report) {
    return {
        {.label = QStringLiteral("No. of mothers attending 1st ANC Visit"),
         .count = report.anc.firstVisit},
        {.label = QStringLiteral("No. of mothers attending 2nd ANC Visit"),
         .count = report.anc.secondVisit},
        {.label = QStringLiteral("No. of mothers attending 3rd ANC Visit"),
         .count = report.anc.thirdVisit},
        {.label = QStringLiteral("No. of mothers attending 4th ANC Visit"),
         .count = report.anc.fourthVisit},
        {.label = QStringLiteral("No. of mothers attending 5th ANC Visit and above"),
         .count = report.anc.fifthPlusVisit},
        {.label = QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED"), .count = report.anc.total},
    };
}

QList<MchLabeledCount> mchMaternityServiceRows(const MchReportData& report) {
    const MchMaternity& m = report.maternity;
    return {
        {.label = QStringLiteral("No. of mothers referred for C-Section"),
         .count = m.referredCsection},
        {.label = QStringLiteral("No. of mothers referred for complications and other emergencies"),
         .count = m.referredComplications},
        {.label = QStringLiteral("No. of infants referred for particular services"),
         .count = m.infantsReferred},
        {.label = QStringLiteral("No. of mothers returning for post-natal care services"),
         .count = m.postnatalReturns},
    };
}

QString mchIntroText(const MchReportData& report) {
    const QString value = report.narratives.intro.trimmed();
    if (!value.isEmpty()) {
        return value;
    }
    return QStringLiteral(
        "This comprises of antenatal, delivery, immunization and family planning as described "
        "in the report below.");
}

QString mchFamilyPlanningNarrative(const MchReportData& report) {
    const QString value = report.narratives.familyPlanning.trimmed();
    if (!value.isEmpty()) {
        return value;
    }
    return QStringLiteral(
               "The unit received %1 clients. The clients were health educated on different "
               "family planning methods and their effects and took up different family planning "
               "methods as follows.")
        .arg(paddedCount(report.familyPlanning.totalServed()));
}

QString mchAntenatalNarrative(const MchReportData& report) {
    const QString value = report.narratives.antenatal.trimmed();
    if (!value.isEmpty()) {
        return value;
    }
    return QStringLiteral(
               "During this period, there were %1 antenatal mothers. The mothers were health "
               "educated about personal hygiene, food nutrition and other elements and "
               "emphasized them to come and deliver with us to get optimal safe care.")
        .arg(report.anc.total);
}

QString mchMaternitySummary(const MchReportData& report) {
    const QString value = report.maternity.summary.trimmed();
    if (!value.isEmpty()) {
        return value;
    }
    const int delivered = report.maternity.deliveredTotal();
    const int referred = report.maternity.referred;
    return QStringLiteral(
               "We admitted %1 client(s), where %2 mother(s) received a clean safe delivery by a "
               "skilled staff and %3 mother(s) were referred. Below is their detailed "
               "information,")
        .arg(report.maternity.admitted)
        .arg(delivered)
        .arg(referred);
}

QString mchYccNarrative(const MchReportData& report) {
    const QString value = report.narratives.ycc.trimmed();
    if (!value.isEmpty()) {
        return value;
    }
    int total = 0;
    for (const MchSexCount& count : report.yccAttendance) {
        total += count.total();
    }
    return QStringLiteral("We offered immunization services to %1 children from the facility.")
        .arg(total);
}

QString mchReportHtml(const MchReportData& report) {
    QString html;
    html +=
        "<html><head><style>"
        "body { font-family: Arial, sans-serif; font-size: 9pt; color: #1f2937; }"
        "h1 { font-size: 14pt; color: #0f766e; text-align: center; margin: 0 0 4px 0; }"
        "h2 { font-size: 11pt; color: #115e59; margin: 14px 0 4px 0; }"
        "h3 { font-size: 10pt; color: #115e59; margin: 10px 0 3px 0; }"
        "p { margin: 4px 0; }"
        ".subtitle { font-size: 9pt; color: #475569; margin: 0 0 8px 0; }"
        ".note { font-size: 8pt; color: #64748b; }"
        "th { background-color: #e7e6e6; font-weight: bold; text-align: center; }"
        ".num { text-align: center; }"
        ".total { background-color: #f2f2f2; font-weight: bold; }"
        ".wide-table { font-size: 7.5pt; }"
        "</style></head><body>";

    html += "<h1>MIDWIFERY DEPARTMENT REPORT FOR THE MONTH OF " +
            htmlEscaped(report.periodLabel().toUpper()) + ".</h1>";
    html += "<p>" + htmlEscaped(mchIntroText(report)) + "</p>";

    html += "<h2>FAMILY PLANNING UNIT.</h2>";
    html += "<p>" + htmlEscaped(mchFamilyPlanningNarrative(report)) + "</p>";
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
    html += "<tr><th>FAMILY PLANNING SERVICE</th><th>NUMBER REGISTERED</th></tr>";
    for (const MchLabeledCount& row : mchFamilyPlanningRows(report)) {
        const bool totalRow = row.label == QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED");
        html += totalRow ? "<tr class=\"total\">" : "<tr>";
        html += "<td>" + htmlEscaped(row.label) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.count) + "</td></tr>";
    }
    html += "</table>";

    html += "<h2>ANTENATAL CARE</h2>";
    html += "<p>" + htmlEscaped(mchAntenatalNarrative(report)) + "</p>";
    html += "<p class=\"note\">ANC counts are extracted automatically from the Antenatal Care "
            "register for this month.</p>";
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
    html += "<tr><th>ANTENATAL SERVICE</th><th>NUMBER REGISTERED</th></tr>";
    for (const MchLabeledCount& row : mchAntenatalRows(report)) {
        const bool totalRow = row.label == QStringLiteral("TOTAL NUMBER OF CLIENTS SERVED");
        html += totalRow ? "<tr class=\"total\">" : "<tr>";
        html += "<td>" + htmlEscaped(row.label) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.count) + "</td></tr>";
    }
    html += "</table>";

    html += "<h2>MATERNITY AND DELIVERIES.</h2>";
    html += "<p>" + htmlEscaped(mchMaternitySummary(report)) + "</p>";
    html += htmlParagraphs(report.maternity.cases);

    html += "<h2>ANC, F.P and MATERNITY ATTENDANCE</h2>";
    const QStringList ageLabels = mchAgeGroupLabels();
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
    html += "<tr><th>AGE RANGE</th>";
    for (const QString& label : ageLabels) {
        html += "<th>" + htmlEscaped(label) + "</th>";
    }
    html += "<th>TOTAL</th></tr>";
    const auto appendAttendanceAgeRow = [&](const QString& label, const MchAgeCounts& counts) {
        html += "<tr><td>" + htmlEscaped(label) + "</td>";
        for (const int count : counts) {
            html += "<td class=\"num\">" + paddedCount(count) + "</td>";
        }
        html += "<td class=\"num total\">" + paddedCount(arrayTotal(counts)) + "</td></tr>";
    };
    appendAttendanceAgeRow(QStringLiteral("Family planning clients"),
                          report.familyPlanning.clientsByAge);
    appendAttendanceAgeRow(QStringLiteral("Antenatal mothers"), report.anc.mothersByAge);
    appendAttendanceAgeRow(QStringLiteral("Mothers who delivered"),
                          report.maternity.deliveredByAge);
    html += "</table>";

    html += "<h2>MATERNITY SERVICES</h2>";
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
    html += "<tr><th>MATERNITY SERVICES</th><th>NUMBER REGISTERED</th></tr>";
    for (const MchLabeledCount& row : mchMaternityServiceRows(report)) {
        html += "<tr><td>" + htmlEscaped(row.label) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.count) + "</td></tr>";
    }
    html += "</table>";

    html += "<h2>YOUNG CHILD CLINIC (YCC)</h2>";
    html += "<p>" + htmlEscaped(mchYccNarrative(report)) + "</p>";

    const QStringList yccLabels = mchYccAgeGroupLabels();
    html += "<h3>YCC Attendance</h3>";
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%" class="wide-table">)";
    html += "<tr><th rowspan=\"2\">AGE RANGE</th>";
    for (const QString& label : yccLabels) {
        html += "<th colspan=\"2\">" + htmlEscaped(label) + "</th>";
    }
    html += "<th rowspan=\"2\">TOTAL</th></tr>";
    html += "<tr>";
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        html += "<th>M</th><th>F</th>";
    }
    html += "</tr>";
    int attendanceGrandTotal = 0;
    html += "<tr><td>NUMBER</td>";
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        const MchSexCount& count = report.yccAttendance[static_cast<std::size_t>(age)];
        attendanceGrandTotal += count.total();
        html += "<td class=\"num\">" + paddedCount(count.male) + "</td>";
        html += "<td class=\"num\">" + paddedCount(count.female) + "</td>";
    }
    html += "<td class=\"num total\">" + paddedCount(attendanceGrandTotal) + "</td></tr>";
    html += "</table>";

    html += "<h3>Immunization</h3>";
    const QStringList antigenLabels = mchImmunizationAntigenLabels();
    html += R"(<table border="1" cellspacing="0" cellpadding="2" width="100%" class="wide-table">)";
    html += "<tr><th rowspan=\"2\">AGE RANGE</th>";
    for (const QString& label : antigenLabels) {
        html += "<th colspan=\"2\" style=\"font-size:7pt;\">" + htmlEscaped(label) + "</th>";
    }
    html += "<th rowspan=\"2\">TOTAL</th></tr><tr>";
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        html += "<th>M</th><th>F</th>";
    }
    html += "</tr>";

    std::array<int, kMchAntigenCount> columnMale{};
    std::array<int, kMchAntigenCount> columnFemale{};
    int immunizationGrandTotal = 0;
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        html += "<tr><td>" + htmlEscaped(yccLabels.at(age)) + "</td>";
        int rowTotal = 0;
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            const MchSexCount& count =
                report.immunization[static_cast<std::size_t>(age)][static_cast<std::size_t>(
                    antigen)];
            columnMale[static_cast<std::size_t>(antigen)] += count.male;
            columnFemale[static_cast<std::size_t>(antigen)] += count.female;
            rowTotal += count.total();
            html += "<td class=\"num\">" + paddedCount(count.male) + "</td>";
            html += "<td class=\"num\">" + paddedCount(count.female) + "</td>";
        }
        immunizationGrandTotal += rowTotal;
        html += "<td class=\"num total\">" + paddedCount(rowTotal) + "</td></tr>";
    }
    html += "<tr class=\"total\"><td>TOTAL</td>";
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        html += "<td class=\"num\">" + paddedCount(columnMale[static_cast<std::size_t>(antigen)]) +
                "</td>";
        html += "<td class=\"num\">" +
                paddedCount(columnFemale[static_cast<std::size_t>(antigen)]) + "</td>";
    }
    html += "<td class=\"num\">" + paddedCount(immunizationGrandTotal) + "</td></tr>";
    html += "</table>";

    auto appendScreeningRow = [&html](const QString& label, const MchScreeningRow& row) {
        html += "<tr><td>" + htmlEscaped(label) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.stat) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.outreach) + "</td>";
        html += "<td class=\"num\">" + paddedCount(row.positive) + "</td></tr>";
    };
    html += "<h3>Screening</h3>";
    html += R"(<table border="1" cellspacing="0" cellpadding="3" width="100%">)";
    html += "<tr><th></th><th>Static</th><th>Outreach</th><th>Tested positive (at both)</th></tr>";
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
    html += "</table>";

    html += "<h2>HOME VISIT</h2>";
    if (!report.narratives.homeVisit.trimmed().isEmpty()) {
        html += htmlParagraphs(report.narratives.homeVisit);
    }

    html += "<h2>Special thanks</h2>";
    if (!report.narratives.closingRemarks.trimmed().isEmpty()) {
        html += htmlParagraphs(report.narratives.closingRemarks);
    }
    html += "<p style=\"text-align:right;\"><b>MCH DEPARTMENT</b></p>";
    html += "<p class=\"note\">Generated by HMIS on " +
            htmlEscaped(QDate::currentDate().toString(QStringLiteral("d MMMM yyyy"))) + ".</p>";
    html += "</body></html>";
    return html;
}
