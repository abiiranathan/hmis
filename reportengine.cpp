#include "reportengine.hpp"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QSet>
#include <algorithm>

namespace {

QStringList normalizedTokens(const QString& normalizedText) {
    return normalizedText.split(' ', Qt::SkipEmptyParts);
}

bool containsWord(const QString& normalizedText, const QString& word) {
    const QStringList tokens = normalizedTokens(normalizedText);
    return tokens.contains(word, Qt::CaseInsensitive);
}

bool containsWordPrefix(const QString& normalizedText, const QString& prefix) {
    const QStringList tokens = normalizedTokens(normalizedText);
    for (const QString& token : tokens) {
        if (token.startsWith(prefix, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

// Matches a whole phrase on token boundaries so short keys such as "uti" or "cp" do not
// accidentally match inside unrelated words.
bool containsPhrase(const QString& normalizedText, const QString& phrase) {
    const QString paddedText = " " + normalizedText + " ";
    const QString paddedPhrase = " " + phrase + " ";
    return paddedText.contains(paddedPhrase, Qt::CaseInsensitive);
}

bool hasAnyPrefix(const QString& text, std::initializer_list<const char*> prefixes) {
    return std::any_of(prefixes.begin(), prefixes.end(), [&](const char* prefix) {
        return containsWordPrefix(text, QString::fromLatin1(prefix));
    });
}

bool hasAnyPhrase(const QString& text, std::initializer_list<const char*> phrases) {
    return std::any_of(phrases.begin(), phrases.end(), [&](const char* phrase) {
        return containsPhrase(text, QString::fromLatin1(phrase));
    });
}

bool isDeathDiagnosis(const QString& text) {
    // A fetal death is not counted as an infant, child, or maternal death.
    if (hasAnyPhrase(
            text, {"foetal death", "feotal death", "fetal death", "stillbirth", "still birth"}) ||
        containsWord(text, "iufd")) {
        return false;
    }
    return hasAnyPrefix(text, {"death", "mortality", "died", "expired"}) ||
           hasAnyPhrase(text, {"deaths in opd", "demise"});
}

bool isMaternalDeath(const QString& text) {
    if (!isDeathDiagnosis(text)) {
        return false;
    }
    return hasAnyPrefix(text, {"maternal", "pregnan", "obstetric", "postpartum", "puerperal",
                               "eclampsia", "pre eclampsia", "abortion", "labour", "labor"});
}

bool isCoughCold(const QString& text) {
    return hasAnyPrefix(text, {"cough", "cold", "influenza", "pharyngitis", "rhinitis", "sinusitis",
                               "laryngitis"}) ||
           hasAnyPhrase(text, {"upper respiratory infection", "upper respiratory tract infection",
                               "common cold"}) ||
           containsWord(text, "urti") || containsWord(text, "flu") ||
           hasAnyPhrase(text, {"common cold disorder"});
}

bool isPneumonia(const QString& text) {
    if (hasAnyPhrase(text, {"no pneumonia", "no pneumonias", "not pneumonia"})) {
        return false;
    }
    if (hasAnyPhrase(
            text, {"severe acute respiratory infection", "severe acute respiratory infections"})) {
        return true;
    }
    return hasAnyPrefix(text, {"pneumonia", "bronchopneumonia", "pneumonitis", "severe pneumonia",
                               "lobar pneumonia", "bronchitis", "bronchiolitis"}) ||
           hasAnyPhrase(text, {"lower respiratory infection", "lower respiratory tract infection",
                               "community acquired pneumonia"});
}

bool isDiarrhoea(const QString& text) {
    return hasAnyPrefix(text, {"diarrhea", "diarrhoea", "gastroenteritis", "cholera"}) ||
           hasAnyPhrase(text, {"acute gastroenteritis", "acute diarrhoea", "acute diarrhea",
                               "watery diarrhoea", "watery diarrhea", "bloody diarrhoea",
                               "bloody diarrhea", "dysentery"});
}

bool isMalnutrition(const QString& text) {
    return hasAnyPrefix(text, {"malnutrition", "kwashiorkor", "marasmus"}) ||
           hasAnyPhrase(text, {"protein deficiency", "severe acute malnutrition"}) ||
           containsWord(text, "sam") || containsWord(text, "mam");
}

bool isCardiac(const QString& text) {
    return hasAnyPrefix(text, {"cardiac", "heart", "cardiovascular", "myocardial", "angina"}) ||
           hasAnyPhrase(text, {"atrial fibrillation"});
}

bool isCervicalScreened(const QString& text) {
    return hasAnyPhrase(
        text, {"cervical cancer screened", "cervical cancer screening", "cervical cancer screen"});
}

bool isCervicalDiagnosed(const QString& text) {
    if (!hasAnyPhrase(text, {"cervical cancer"})) {
        return false;
    }
    return !containsWordPrefix(text, "screen") || containsWordPrefix(text, "positive");
}

bool isCervicalTreated(const QString& text) {
    return hasAnyPhrase(text, {"cervical cancer"}) &&
           hasAnyPrefix(text, {"treat", "therapy", "chemo", "radiat", "surgery"});
}

}  // namespace

QString normalizeReportAgeCategory(const QString& category) {
    QString trimmed = category.trimmed();
    if (trimmed.compare("5 - 9 years", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("6 - 9 years");
    }
    return trimmed;
}

QString hmis105AgeCategory(const QString& category) {
    const QString normalized = normalizeReportAgeCategory(category);
    if (normalized.compare("5 years", Qt::CaseInsensitive) == 0 ||
        normalized.compare("6 - 9 years", Qt::CaseInsensitive) == 0) {
        return QStringLiteral("5 - 9 years");
    }
    return normalized;
}

std::optional<ReportAgeGroup> reportAgeGroupFromCategory(const QString& category) {
    const QString normalized = normalizeReportAgeCategory(category);
    if (normalized.compare("0 - 28 days", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::ZeroTo28Days;
    }
    if (normalized.compare("29 days - 4 years", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::Days29To4Years;
    }
    if (normalized.compare("5 years", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::FiveYears;
    }
    if (normalized.compare("6 - 9 years", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::SixToNineYears;
    }
    if (normalized.compare("10 - 19 years", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::TenToNineteenYears;
    }
    if (normalized.compare("20 years and above", Qt::CaseInsensitive) == 0) {
        return ReportAgeGroup::TwentyYearsAndAbove;
    }
    return std::nullopt;
}

void AgeSexMatrix::add(ReportAgeGroup age, const QString& sex) {
    const auto ageIndex = static_cast<std::size_t>(age);
    if (ageIndex >= counts.size()) {
        return;
    }
    if (sex.compare("Male", Qt::CaseInsensitive) == 0) {
        counts[ageIndex][0]++;
    } else if (sex.compare("Female", Qt::CaseInsensitive) == 0) {
        counts[ageIndex][1]++;
    }
}

int AgeSexMatrix::maleTotal() const {
    int total = 0;
    for (const auto& age : counts) {
        total += age[0];
    }
    return total;
}

int AgeSexMatrix::femaleTotal() const {
    int total = 0;
    for (const auto& age : counts) {
        total += age[1];
    }
    return total;
}

int AgeSexMatrix::total() const { return maleTotal() + femaleTotal(); }

QString ConsultationReportData::periodEndingText() const {
    if (year <= 0 || month < 1 || month > 12) {
        return {};
    }
    const QDate endDate(year, month, QDate(year, month, 1).daysInMonth());
    const int day = endDate.day();
    const int lastTwo = day % 100;
    QString suffix = "TH";
    if (lastTwo < 11 || lastTwo > 13) {
        switch (day % 10) {
            case 1:
                suffix = "ST";
                break;
            case 2:
                suffix = "ND";
                break;
            case 3:
                suffix = "RD";
                break;
            default:
                break;
        }
    }
    const QString monthName =
        QLocale(QLocale::English).monthName(month, QLocale::LongFormat).toUpper();
    return QString("%1%2 %3, %4").arg(day).arg(suffix).arg(monthName).arg(year);
}

QStringList ConsultationReportData::ageGroupLabels() {
    return {"0 – 28 days", "29 days – 4 years", "5 years",
            "6 – 9 years", "10 – 19 years",     "20 years & Above"};
}

QStringList ConsultationReportData::ageGroupShortLabels() {
    return {"0 – 28 DAYS", "29 DAYS – 4 YRS", "5 YRS", "6 – 9 YRS", "10 – 19 YRS", "≥ 20 YRS"};
}

QString DiagnosisClassifier::normalize(const QString& diagnosis) {
    QString text = diagnosis.toLower().trimmed();

    // Normalize common spelling variants present in the live database.
    text.replace("diarrhoea", "diarrhea");
    text.replace("pnuemonia", "pneumonia");
    text.replace("syhpillis", "syphilis");
    text.replace("conjuctivitis", "conjunctivitis");
    text.replace("haemorrhage", "hemorrhage");
    text.replace("haemorrhoid", "hemorrhoid");
    text.replace("tinea carporis", "tinea corporis");
    text.replace("tinea carpitis", "tinea corporis");
    text.replace("kheloid", "keloid");
    text.replace("transimted", "transmitted");

    QString normalized;
    normalized.reserve(text.size());
    bool lastWasSpace = true;
    for (const QChar ch : text) {
        if (ch.isLetterOrNumber()) {
            normalized.append(ch);
            lastWasSpace = false;
        } else if (!lastWasSpace) {
            normalized.append(' ');
            lastWasSpace = true;
        }
    }
    return normalized.trimmed();
}

QStringList DiagnosisClassifier::categoriesFor(const QString& diagnosis) {
    const QString text = normalize(diagnosis);
    QStringList categories;
    if (text.isEmpty() || text == "none") {
        return categories;
    }

    auto addIf = [&](bool condition, const QString& key) {
        if (condition && !categories.contains(key)) {
            categories << key;
        }
    };

    // FEVERS: all fever/febrile presentations including malaria (the common entry point).
    addIf(hasAnyPrefix(text, {"fever", "febrile", "malaria"}) ||
              hasAnyPhrase(text, {"malaria in pregnancy", "malaria confirmed"}),
          "fevers");

    const bool malaria = hasAnyPrefix(text, {"malaria"}) || containsWord(text, "malaria");
    addIf(malaria, "tested_malaria");
    addIf(malaria && (containsWord(text, "confirmed") || containsWord(text, "positive")),
          "malaria_positive");

    addIf(isCoughCold(text), "cough_cold_not_pneumonia");
    addIf(isPneumonia(text), "pneumonia");

    const bool tbScreened =
        hasAnyPrefix(text, {"tubercul"}) || containsWord(text, "ptb") || containsWord(text, "tb") ||
        hasAnyPhrase(text, {"tb screening", "screened for tb", "presumptive mdr tb", "mdr tb"});
    addIf(tbScreened, "screened_tb");

    addIf(hasAnyPrefix(text, {"syphilis", "gonorrhea", "gonorrhoea", "gonococcal", "chlamydia",
                              "trichomoniasis", "herpes", "sexually"}) ||
              hasAnyPhrase(
                  text, {"genital ulcer", "genital ulcers", "urethral discharge",
                         "urethral discharges", "genital wart", "genital warts", "genital herpes"}),
          "stis");

    addIf(containsWord(text, "uti") || hasAnyPrefix(text, {"cystitis"}) ||
              hasAnyPhrase(text, {"urinary tract infection", "urinary tract infections"}),
          "uti");

    const bool historyOnly = containsPhrase(text, "dementia due to stroke");
    addIf(!historyOnly &&
              (hasAnyPrefix(text, {"hypertens"}) || hasAnyPhrase(text, {"high blood pressure"})),
          "htn");

    addIf(!historyOnly && (hasAnyPrefix(text, {"diabet", "hyperglyc", "hyperglycaem"})), "dm");

    const bool skinContextExcluded =
        hasAnyPrefix(text, {"corneal", "mastoid"}) ||
        hasAnyPhrase(text, {"oral candidiasis", "vaginal candidiasis", "vulvo vaginal candidosis"});
    const bool skin =
        !skinContextExcluded &&
        (hasAnyPrefix(text, {"dermatit", "eczema", "cellulit", "abscess", "tinea", "folliculit",
                             "impetigo", "paronychia", "onychomycos", "wart", "keloid", "scar",
                             "wound", "candidiasis", "candidosis"}) ||
         hasAnyPhrase(text, {"skin disease", "skin diseases", "bed sore", "bed sores",
                             "healing scar", "healing scars"}) ||
         hasAnyPrefix(text, {"capitis", "corporis", "pedis"}) || containsWord(text, "corporis") ||
         containsWord(text, "capitis") || containsWord(text, "pedis"));
    addIf(skin, "skin_diseases");

    addIf(hasAnyPrefix(text, {"epilep", "seizure", "convulsion"}), "epilepsy");
    addIf(hasAnyPhrase(text, {"cerebral palsy"}) || containsWord(text, "cp"), "cp");
    addIf(hasAnyPrefix(text, {"typhoid"}), "typhoid");
    addIf(hasAnyPrefix(text, {"dysentery"}), "dysentery");

    // Helper categories used by the selected-cases table.
    addIf(isDiarrhoea(text), "diarrhoea");
    addIf(isMalnutrition(text), "malnutrition");
    addIf(isCardiac(text), "cardiac");

    const bool cervical = hasAnyPhrase(text, {"cervical cancer"});
    addIf(isCervicalScreened(text), "cervical_screened");
    addIf(isCervicalDiagnosed(text), "cervical_diagnosed");
    addIf(cervical && isCervicalTreated(text), "cervical_treated");

    const bool death = isDeathDiagnosis(text);
    addIf(death, "death");
    addIf(isMaternalDeath(text), "maternal_death");

    return categories;
}

bool DiagnosisClassifier::matches(const QString& diagnosis, const QString& categoryKey) {
    return categoriesFor(diagnosis).contains(categoryKey);
}

QStringList DiagnosisClassifier::ailmentKeys() {
    return {"fevers",
            "tested_malaria",
            "malaria_positive",
            "cough_cold_not_pneumonia",
            "pneumonia",
            "screened_tb",
            "stis",
            "uti",
            "htn",
            "dm",
            "skin_diseases",
            "epilepsy",
            "cp",
            "typhoid",
            "dysentery"};
}

QStringList DiagnosisClassifier::ailmentLabels() {
    return {"FEVERS",
            "TESTED MALARIA",
            "MALARIA POSITIVE",
            "COUGH/COLD NOT PNEUMONIA",
            "PNEUMONIA",
            "SCREENED FOR TB",
            "STIS",
            "UTI",
            "HTN",
            "DM",
            "SKIN DISEASES",
            "EPILEPSY",
            "CP",
            "TYPHOID",
            "DYSENTERY"};
}

static void addAgeSexMatrix(AgeSexMatrix& destination, const AgeSexMatrix& source) {
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        destination.counts[static_cast<std::size_t>(age)][0] +=
            source.counts[static_cast<std::size_t>(age)][0];
        destination.counts[static_cast<std::size_t>(age)][1] +=
            source.counts[static_cast<std::size_t>(age)][1];
    }
}

ConsultationReportData buildConsultationReport(const HMISData& rows, int year, int month) {
    return buildConsultationReport(rows, ReferralData{}, year, month);
}

ConsultationReportData buildConsultationReport(const HMISData& rows, const ReferralData& referrals,
                                               int year, int month) {
    ConsultationReportData report;
    report.year = year;
    report.month = month;

    const QStringList ailmentKeys = DiagnosisClassifier::ailmentKeys();
    const QStringList ailmentLabels = DiagnosisClassifier::ailmentLabels();
    for (const QString& label : ailmentLabels) {
        report.ailments.append(AilmentRow{.label = label});
    }

    const QStringList selectedLabels = {
        "No. of children (0-5 years) served in the period",
        "No. of children (0-5 years) diagnosed with pneumonia",
        "No. of children (0-5 years) diagnosed with diarrhoea",
        "No. of children (0-5 years) diagnosed with malnutrition",
        "No. of children (0-5 years) diagnosed with URTI (not pneumonia)",
        "No. of children (0-5 years) diagnosed with malaria",
        "No. of adults diagnosed with hypertension",
        "No. of adults diagnosed with cardiac conditions",
        "No. of women screened for cervical cancer",
        "No. of women diagnosed with cervical cancer",
        "No. of women treated for cervical cancer",
        "No. of infants (0-28 days) deaths during the reporting period",
        "No. of deaths of children (28 days - 5 years) in the reporting period",
        "No. of maternal deaths",
    };
    for (const QString& label : selectedLabels) {
        report.selectedCases.append(SelectedCaseRow{.label = label, .count = 0});
    }

    QHash<QString, QStringList> categoryCache;

    for (const HMISRow& row : rows) {
        report.attendance.total++;
        const auto ageOpt = reportAgeGroupFromCategory(row.ageCategory);
        if (!ageOpt.has_value()) {
            continue;
        }
        const ReportAgeGroup age = *ageOpt;
        const int ageIndex = static_cast<int>(age);
        report.attendance.bySex.add(age, row.sex);
        if (row.newAttendance.compare("NO", Qt::CaseInsensitive) == 0) {
            report.reattendances.add(age, row.sex);
        }

        const bool childUnderFive = ageIndex <= static_cast<int>(ReportAgeGroup::FiveYears);
        const bool adult = age == ReportAgeGroup::TwentyYearsAndAbove;
        const bool female = row.sex.compare("Female", Qt::CaseInsensitive) == 0;

        // Match a case at most once per report category, even if several free-text
        // diagnoses on the same row map to the same category.
        QSet<QString> matched;
        for (const QString& diagnosis : row.diagnoses) {
            const QString trimmed = diagnosis.trimmed();
            if (trimmed.isEmpty() || trimmed.compare("None", Qt::CaseInsensitive) == 0) {
                continue;
            }
            auto it = categoryCache.find(trimmed);
            if (it == categoryCache.end()) {
                it = categoryCache.insert(trimmed, DiagnosisClassifier::categoriesFor(trimmed));
            }
            for (const QString& category : it.value()) {
                matched.insert(category);
            }
        }

        auto incrementAilment = [&](const QString& key) {
            const int index = ailmentKeys.indexOf(key);
            if (index >= 0) {
                report.ailments[index].counts.add(age, row.sex);
            }
        };
        for (const QString& key : ailmentKeys) {
            if (matched.contains(key)) {
                incrementAilment(key);
            }
        }

        if (childUnderFive) {
            report.selectedCases[0].count++;
            if (matched.contains("pneumonia")) {
                report.selectedCases[1].count++;
            }
            if (matched.contains("diarrhoea")) {
                report.selectedCases[2].count++;
            }
            if (matched.contains("malnutrition")) {
                report.selectedCases[3].count++;
            }
            if (matched.contains("cough_cold_not_pneumonia")) {
                report.selectedCases[4].count++;
            }
            if (matched.contains("tested_malaria")) {
                report.selectedCases[5].count++;
            }
        }

        if (adult) {
            if (matched.contains("htn")) {
                report.selectedCases[6].count++;
            }
            if (matched.contains("cardiac")) {
                report.selectedCases[7].count++;
            }
        }

        if (female) {
            if (matched.contains("cervical_screened")) {
                report.selectedCases[8].count++;
            }
            if (matched.contains("cervical_diagnosed")) {
                report.selectedCases[9].count++;
            }
            if (matched.contains("cervical_treated")) {
                report.selectedCases[10].count++;
            }
        }

        if (matched.contains("death")) {
            if (age == ReportAgeGroup::ZeroTo28Days) {
                report.selectedCases[11].count++;
            }
            if (age == ReportAgeGroup::Days29To4Years || age == ReportAgeGroup::FiveYears) {
                report.selectedCases[12].count++;
            }
        }
        if (female && matched.contains("maternal_death")) {
            report.selectedCases[13].count++;
        }
    }

    QMap<QString, AgeSexMatrix> referralsByDestination;
    for (const ReferralRow& referral : referrals) {
        const auto ageOpt = reportAgeGroupFromCategory(referral.ageCategory);
        if (!ageOpt.has_value()) {
            continue;
        }
        const QString destination = referral.referredTo.trimmed().isEmpty()
                                        ? QStringLiteral("Not specified")
                                        : referral.referredTo.trimmed();
        report.referrals.counts.add(*ageOpt, referral.sex);
        referralsByDestination[destination].add(*ageOpt, referral.sex);
    }

    for (auto it = referralsByDestination.cbegin(); it != referralsByDestination.cend(); ++it) {
        report.referrals.byDestination.append(
            ReferralDestinationRow{.destination = it.key(), .counts = it.value()});
    }
    std::sort(report.referrals.byDestination.begin(), report.referrals.byDestination.end(),
              [](const ReferralDestinationRow& left, const ReferralDestinationRow& right) {
                  if (left.counts.total() != right.counts.total()) {
                      return left.counts.total() > right.counts.total();
                  }
                  return left.destination.compare(right.destination, Qt::CaseInsensitive) < 0;
              });

    return report;
}

QString PeriodReportData::periodLabel() const {
    if (startMonth < 1 || endMonth < startMonth) {
        return QString::number(year);
    }
    const QLocale locale(QLocale::English);
    const QString start = locale.monthName(startMonth, QLocale::LongFormat);
    const QString end = locale.monthName(endMonth, QLocale::LongFormat);
    if (startMonth == endMonth) {
        return QString("%1 %2").arg(start).arg(year);
    }
    return QString("%1 – %2 %3").arg(start, end).arg(year);
}

QString PeriodReportData::reportTitle() const {
    return annual ? QString("Annual Report %1").arg(year)
                  : QString("BI ANNUAL REPORT, %1").arg(year);
}

PeriodReportData buildPeriodReport(const QList<ConsultationReportData>& monthly, int year,
                                   int startMonth, int endMonth, bool annual) {
    PeriodReportData period;
    period.year = year;
    period.startMonth = startMonth;
    period.endMonth = endMonth;
    period.annual = annual;
    period.monthly = monthly;
    period.aggregate.year = year;
    period.aggregate.month = endMonth;

    const QStringList ailmentLabels = DiagnosisClassifier::ailmentLabels();
    QStringList selectedLabels;
    if (!monthly.isEmpty()) {
        for (const SelectedCaseRow& row : monthly.first().selectedCases) {
            selectedLabels << row.label;
        }
    }

    for (const QString& label : selectedLabels) {
        period.aggregate.selectedCases.append(SelectedCaseRow{.label = label, .count = 0});
    }
    for (const QString& label : ailmentLabels) {
        period.aggregate.ailments.append(AilmentRow{.label = label});
    }

    QMap<QString, AgeSexMatrix> referralDestinations;
    for (const ConsultationReportData& monthReport : monthly) {
        period.aggregate.attendance.total += monthReport.attendance.total;
        addAgeSexMatrix(period.aggregate.attendance.bySex, monthReport.attendance.bySex);
        addAgeSexMatrix(period.aggregate.reattendances, monthReport.reattendances);

        for (int i = 0;
             i < monthReport.selectedCases.size() && i < period.aggregate.selectedCases.size();
             ++i) {
            period.aggregate.selectedCases[i].count += monthReport.selectedCases[i].count;
        }

        for (int i = 0; i < monthReport.ailments.size() && i < period.aggregate.ailments.size();
             ++i) {
            addAgeSexMatrix(period.aggregate.ailments[i].counts, monthReport.ailments[i].counts);
        }

        addAgeSexMatrix(period.aggregate.referrals.counts, monthReport.referrals.counts);
        for (const ReferralDestinationRow& row : monthReport.referrals.byDestination) {
            addAgeSexMatrix(referralDestinations[row.destination], row.counts);
        }
    }

    for (auto it = referralDestinations.cbegin(); it != referralDestinations.cend(); ++it) {
        period.aggregate.referrals.byDestination.append(
            ReferralDestinationRow{.destination = it.key(), .counts = it.value()});
    }
    std::sort(period.aggregate.referrals.byDestination.begin(),
              period.aggregate.referrals.byDestination.end(),
              [](const ReferralDestinationRow& left, const ReferralDestinationRow& right) {
                  if (left.counts.total() != right.counts.total()) {
                      return left.counts.total() > right.counts.total();
                  }
                  return left.destination.compare(right.destination, Qt::CaseInsensitive) < 0;
              });

    return period;
}
