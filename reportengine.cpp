#include "reportengine.hpp"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <algorithm>

namespace {

bool containsWord(const QString& normalizedText, const char* word) {
    const QLatin1String needle(word);
    if (needle.isEmpty()) {
        return false;
    }
    qsizetype from = 0;
    while (true) {
        const qsizetype pos = normalizedText.indexOf(needle, from, Qt::CaseInsensitive);
        if (pos < 0) {
            return false;
        }
        const qsizetype end = pos + needle.size();
        const bool leftBoundary = (pos == 0) || normalizedText.at(pos - 1) == QLatin1Char(' ');
        const bool rightBoundary =
            (end == normalizedText.size()) || normalizedText.at(end) == QLatin1Char(' ');
        if (leftBoundary && rightBoundary) {
            return true;
        }
        from = pos + 1;
    }
}

bool containsWordPrefix(const QString& normalizedText, const char* prefix) {
    const QLatin1String needle(prefix);
    const QStringView text(normalizedText);
    qsizetype start = 0;
    while (start < text.size()) {
        qsizetype end = text.indexOf(QLatin1Char(' '), start);
        if (end < 0) {
            end = text.size();
        }
        if (text.sliced(start, end - start).startsWith(needle, Qt::CaseInsensitive)) {
            return true;
        }
        start = end + 1;
    }
    return false;
}

// Matches a whole phrase on token boundaries so short keys such as "uti" or "cp" do not
// accidentally match inside unrelated words.
bool containsPhrase(const QString& normalizedText, const char* phrase) {
    const QLatin1String needle(phrase);
    if (needle.isEmpty()) {
        return false;
    }
    qsizetype from = 0;
    while (true) {
        const qsizetype pos = normalizedText.indexOf(needle, from, Qt::CaseInsensitive);
        if (pos < 0) {
            return false;
        }
        const qsizetype end = pos + needle.size();
        const bool leftBoundary = (pos == 0) || normalizedText.at(pos - 1) == QLatin1Char(' ');
        const bool rightBoundary =
            (end == normalizedText.size()) || normalizedText.at(end) == QLatin1Char(' ');
        if (leftBoundary && rightBoundary) {
            return true;
        }
        from = pos + 1;
    }
}

bool containsExactWordCaseSensitive(const QString& rawText, const char* word) {
    const QLatin1String needle(word);
    qsizetype index = 0;
    while ((index = rawText.indexOf(needle, index, Qt::CaseSensitive)) != -1) {
        const bool leftBoundary = (index == 0) || !rawText.at(index - 1).isLetterOrNumber();
        const qsizetype afterIndex = index + needle.size();
        const bool rightBoundary =
            (afterIndex >= rawText.size()) || !rawText.at(afterIndex).isLetterOrNumber();
        if (leftBoundary && rightBoundary) {
            return true;
        }
        index += needle.size();
    }
    return false;
}

bool hasAnyPrefix(const QString& text, std::initializer_list<const char*> prefixes) {
    return std::any_of(prefixes.begin(), prefixes.end(),
                       [&](const char* prefix) { return containsWordPrefix(text, prefix); });
}

bool hasAnyPhrase(const QString& text, std::initializer_list<const char*> phrases) {
    return std::any_of(phrases.begin(), phrases.end(),
                       [&](const char* phrase) { return containsPhrase(text, phrase); });
}

bool isDeathDiagnosis(const QString& text) {
    // A fetal death / stillbirth is not counted as an infant, child, or maternal death.
    if (hasAnyPhrase(text, {"fetal death", "intrauterine fetal death", "stillbirth", "still birth",
                            "stillborn", "macerated stillbirth", "fresh stillbirth"}) ||
        containsWord(text, "iufd") || containsWord(text, "msb") || containsWord(text, "fsb")) {
        return false;
    }
    return hasAnyPrefix(text, {"death", "mortality", "died", "expired"}) ||
           hasAnyPhrase(
               text, {"deaths in opd", "demise", "brought in dead", "dead on arrival",
                      "passed away", "opd bid", "bid opd", "bid case", "early nnd", "late nnd"}) ||
           containsWord(text, "doa") || text == "bid" || text == "nnd";
}

bool isMaternalDeath(const QString& text) {
    if (!isDeathDiagnosis(text)) {
        return false;
    }
    return hasAnyPrefix(text,
                        {
                            "maternal",
                            "pregnan",
                            "obstetric",
                            "postpartum",
                            "puerperal",
                            "eclampsia",
                            "preeclampsia",
                            "abortion",
                            "labour",
                            "labor",
                            "ectopic",
                        }) ||
           hasAnyPhrase(text, {"pre eclampsia", "ruptured uterus", "uterine rupture",
                               "retained placenta", "hellp syndrome"}) ||
           containsWord(text, "pph") || containsWord(text, "aph");
}

bool isPneumonia(const QString& text) {
    if (hasAnyPhrase(
            text, {"no pneumonia", "no pneumonias", "not pneumonia", "negative for pneumonia"})) {
        return false;
    }
    if (hasAnyPhrase(
            text,
            {"severe acute respiratory infection", "severe acute respiratory infections",
             "severe pneumonia", "lobar pneumonia", "community acquired pneumonia",
             "hospital acquired pneumonia", "aspiration pneumonia", "atypical pneumonia",
             "lower respiratory infection", "lower respiratory tract infection",
             "lower respiratory tract infections", "chest infection", "acute chest infection"})) {
        return true;
    }
    return hasAnyPrefix(text,
                        {
                            "pneumonia",
                            "bronchopneumonia",
                            "pneumonitis",
                            "bronchitis",
                            "bronchiolitis",
                            "pneumocystis",
                        }) ||
           containsWord(text, "lrti") || containsWord(text, "lrtis") ||
           containsWord(text, "sari") || containsWord(text, "pcp");
}

bool isCoughCold(const QString& text) {
    if (isPneumonia(text)) {
        return false;
    }
    const bool coldMatch = containsWordPrefix(text, "cold") &&
                           !hasAnyPhrase(text, {"cold abscess", "cold sore", "cold sores"});
    return coldMatch ||
           hasAnyPrefix(text,
                        {
                            "cough",
                            "influenza",
                            "pharyngitis",
                            "rhinitis",
                            "sinusitis",
                            "laryngitis",
                            "tonsillitis",
                            "tonsillopharyngitis",
                            "pharyngotonsillitis",
                            "nasopharyngitis",
                            "rhinosinusitis",
                            "coryza",
                            "tracheitis",
                            "croup",
                        }) ||
           hasAnyPhrase(text,
                        {
                            "upper respiratory infection",
                            "upper respiratory tract infection",
                            "upper respiratory tract infections",
                            "acute respiratory infection",
                            "acute respiratory tract infection",
                            "common cold",
                            "common cold disorder",
                            "sore throat",
                            "flu like illness",
                            "influenza like illness",
                            "whooping cough",
                        }) ||
           containsWord(text, "urti") || containsWord(text, "urtis") || containsWord(text, "flu") ||
           containsWord(text, "ili") || containsWord(text, "ari");
}

bool isDiarrhoea(const QString& text, const QString& rawDiagnosis) {
    if (hasAnyPhrase(text, {"no diarrhea", "not diarrhea", "negative for diarrhea"})) {
        return false;
    }

    const bool ageNonDiarrhealContext =
        hasAnyPhrase(text, {"for age", "gestational age", "old age", "bone age", "under age",
                            "over age", "school age", "mental age"});
    const bool ageGastroenteritis =
        !ageNonDiarrhealContext &&
        (text == "age" ||
         hasAnyPhrase(
             text, {"age with dehydration", "age without dehydration", "age no dehydration",
                    "age some dehydration", "age severe dehydration", "severe age", "acute age"}) ||
         containsExactWordCaseSensitive(rawDiagnosis, "AGE"));

    return ageGastroenteritis ||
           hasAnyPrefix(text, {"diarrhea", "gastroenteritis", "cholera", "dysentery", "shigell",
                               "rotavir", "giardi", "enterocolitis"}) ||
           hasAnyPhrase(text,
                        {
                            "acute gastroenteritis", "acute diarrhea",
                            "watery diarrhea",       "bloody diarrhea",
                            "persistent diarrhea",   "chronic diarrhea",
                            "acute diarrheal",       "diarrhea with blood",
                            "loose stools",          "watery stools",
                            "bloody stools",         "running stomach",
                            "loose motions",         "acute ge",
                            "vibrio cholerae",       "amoebic dysentery",
                            "amebic dysentery",      "bacillary dysentery",
                            "intestinal amoebiasis", "intestinal amebiasis",
                        }) ||
           containsWord(text, "awd");
}

bool isMalnutrition(const QString& text) {
    return hasAnyPrefix(text, {"malnutrit", "malnourish", "undernutrit", "undernourish",
                               "kwashiorkor", "marasm"}) ||
           hasAnyPhrase(text, {"protein deficiency", "protein energy malnutrition",
                               "protein calorie malnutrition", "severe acute malnutrition",
                               "moderate acute malnutrition", "global acute malnutrition",
                               "acute malnutrition", "chronic malnutrition", "failure to thrive",
                               "nutritional edema", "low muac", "red muac", "yellow muac",
                               "severe wasting", "moderate wasting"}) ||
           containsWord(text, "sam") || containsWord(text, "mam") || containsWord(text, "pem") ||
           containsWord(text, "ftt") || containsWord(text, "stunting") ||
           containsWord(text, "stunted") || containsWord(text, "wasting") ||
           containsWord(text, "wasted") || containsWord(text, "underweight");
}

bool isCardiac(const QString& text) {
    return hasAnyPrefix(
               text, {"cardiac", "heart", "cardiovascular", "myocardial", "angina", "cardiomyopath",
                      "pericardit", "endocardit", "myocardit", "arrhythmi"}) ||
           hasAnyPhrase(text,
                        {"atrial fibrillation", "rheumatic heart disease", "rheumatic fever",
                         "coronary artery disease", "ischemic heart disease",
                         "ischaemic heart disease", "hypertensive heart disease", "cor pulmonale",
                         "pericardial effusion", "mitral stenosis", "mitral regurgitation",
                         "aortic stenosis", "aortic regurgitation", "acute coronary syndrome",
                         "heart block", "congestive cardiac failure", "congestive heart failure",
                         "cardiac failure", "heart failure"}) ||
           containsWord(text, "ccf") || containsWord(text, "chf") || containsWord(text, "rhd") ||
           containsWord(text, "ihd") || containsWord(text, "hhd") || containsWord(text, "dcm") ||
           containsWord(text, "ppcm") || containsWord(text, "afib") || containsWord(text, "svt") ||
           containsWord(text, "stemi") || containsWord(text, "nstemi");
}

bool hasCervicalCancerTerm(const QString& text) {
    return hasAnyPhrase(text, {"cervical cancer", "ca cervix", "ca cx", "carcinoma of cervix",
                               "carcinoma of the cervix", "cervical carcinoma", "cancer of cervix",
                               "cancer of the cervix"});
}

bool isCervicalScreened(const QString& text) {
    return hasAnyPhrase(
        text, {"cervical cancer screened", "cervical cancer screening", "cervical cancer screen",
               "screened for cervical cancer", "cervical screening", "ca cervix screening",
               "ca cx screening", "via positive", "via negative", "via screening", "via test",
               "via done", "cervical via", "visual inspection with acetic acid", "pap smear",
               "cervical smear", "hpv screening"});
}

bool isCervicalDiagnosed(const QString& text) {
    if (!hasCervicalCancerTerm(text)) {
        return false;
    }
    if (hasAnyPhrase(text, {"negative", "ruled out", "not cervical cancer"})) {
        return false;
    }
    return !containsWordPrefix(text, "screen") || containsWordPrefix(text, "positive") ||
           containsWordPrefix(text, "confirm") || containsWordPrefix(text, "diagnos");
}

bool isCervicalTreated(const QString& text) {
    const bool cervicalContext =
        hasCervicalCancerTerm(text) ||
        hasAnyPhrase(text, {"cervical precancer", "cervical lesion", "via positive"});
    if (!cervicalContext) {
        return false;
    }
    return hasAnyPrefix(text, {"treat", "therapy", "chemo", "radiat", "surgery", "cryo", "ablat",
                               "thermocoag", "hysterect"}) ||
           containsWord(text, "leep") ||
           hasAnyPhrase(text, {"thermal ablation", "palliative care"});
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
    QString normalized = normalizeReportAgeCategory(category);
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

    // Normalize lab positivity/negativity markers before stripping punctuation.
    text.replace("+ve", " positive ");
    text.replace("-ve", " negative ");
    text.replace("+++", " positive ");
    text.replace("++", " positive ");
    text.replace("malaria+", "malaria positive ");
    text.replace("mrdt+", "mrdt positive ");
    text.replace("rdt+", "rdt positive ");
    text.replace("mps+", "mps positive ");
    text.replace("bs+", "bs positive ");

    // Normalize common spelling variants present in live OPD / HMIS databases.
    text.replace("diarrhoea", "diarrhea");
    text.replace("diarhoea", "diarrhea");
    text.replace("diarhea", "diarrhea");
    text.replace("diarroea", "diarrhea");
    text.replace("diahorrea", "diarrhea");
    text.replace("diarrhoae", "diarrhea");
    text.replace("pnuemonia", "pneumonia");
    text.replace("pnemonia", "pneumonia");
    text.replace("pneumona", "pneumonia");
    text.replace("pneumnia", "pneumonia");
    text.replace("pneumonea", "pneumonia");
    text.replace("tyhpoid", "typhoid");
    text.replace("typoid", "typhoid");
    text.replace("typhod", "typhoid");
    text.replace("tyhoid", "typhoid");
    text.replace("malaira", "malaria");
    text.replace("malria", "malaria");
    text.replace("maleria", "malaria");
    text.replace("dyssentery", "dysentery");
    text.replace("dysentry", "dysentery");
    text.replace("disentery", "dysentery");
    text.replace("syhpillis", "syphilis");
    text.replace("syphillis", "syphilis");
    text.replace("syphlis", "syphilis");
    text.replace("sypilis", "syphilis");
    text.replace("gonorrhoea", "gonorrhea");
    text.replace("gonorhea", "gonorrhea");
    text.replace("gonorea", "gonorrhea");
    text.replace("gonnorhea", "gonorrhea");
    text.replace("conjuctivitis", "conjunctivitis");
    text.replace("haemorrhage", "hemorrhage");
    text.replace("haemorrhoid", "hemorrhoid");
    text.replace("oedema", "edema");
    text.replace("foetal", "fetal");
    text.replace("feotal", "fetal");
    text.replace("anaemia", "anemia");
    text.replace("paediatric", "pediatric");
    text.replace("hyperglycaemia", "hyperglycemia");
    text.replace("tinea carporis", "tinea corporis");
    text.replace("tinea carpitis", "tinea corporis");
    text.replace("kheloid", "keloid");
    text.replace("transimted", "transmitted");
    text.replace("transmited", "transmitted");
    text.replace("hypertention", "hypertension");
    text.replace("hypertesion", "hypertension");
    text.replace("hypertansion", "hypertension");
    text.replace("diabetis", "diabetes");
    text.replace("diabates", "diabetes");
    text.replace("diabeties", "diabetes");
    text.replace("epilepcy", "epilepsy");
    text.replace("epilepsi", "epilepsy");
    text.replace("kwashiokor", "kwashiorkor");
    text.replace("kwashokor", "kwashiorkor");
    text.replace("kwashikor", "kwashiorkor");
    text.replace("kwashiorko", "kwashiorkor");
    text.replace("gastroentritis", "gastroenteritis");
    text.replace("gastroentiritis", "gastroenteritis");
    text.replace("bronchiolits", "bronchiolitis");
    text.replace("broncholitis", "bronchiolitis");
    text.replace("dermatits", "dermatitis");
    text.replace("cellulits", "cellulitis");
    text.replace("abcess", "abscess");
    text.replace("scabbies", "scabies");
    text.replace("tonsilopharyngitis", "tonsillopharyngitis");
    text.replace("tonsilitis", "tonsillitis");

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

static QStringList computeCategoriesFor(const QString& diagnosis) {
    const QString text = DiagnosisClassifier::normalize(diagnosis);
    QStringList categories;
    if (text.isEmpty() || text == "none") {
        return categories;
    }

    const auto addIf = [&](bool condition, const QString& key) {
        if (condition && !categories.contains(key)) {
            categories << key;
        }
    };

    const bool malariaNegated =
        hasAnyPhrase(text, {"no malaria", "malaria negative", "negative for malaria", "not malaria",
                            "no mps"}) ||
        containsWord(text, "negative");
    const bool malariaLabTerms =
        containsWord(text, "mrdt") || containsWord(text, "mps") ||
        hasAnyPhrase(text, {"malaria rdt", "bs for mps", "b s for mps", "bs for malaria",
                            "b s for malaria", "plasmodium falciparum", "p falciparum"});
    const bool malariaTerms =
        hasAnyPrefix(text, {"malaria"}) ||
        hasAnyPhrase(text, {"malaria in pregnancy", "malaria confirmed", "blackwater fever"}) ||
        containsWord(text, "mip") || malariaLabTerms;
    const bool malaria = !malariaNegated && malariaTerms;

    // FEVERS: all fever/febrile presentations including malaria (the common entry point).
    addIf(hasAnyPrefix(text, {"fever", "febrile", "pyrexia", "hyperpyrexia"}) ||
              containsWord(text, "puo") || malaria,
          "fevers");

    addIf(malaria || malariaLabTerms || hasAnyPrefix(text, {"malaria"}), "tested_malaria");
    addIf(malaria && (containsWord(text, "confirmed") || containsWord(text, "positive") ||
                      containsWord(text, "pos") || hasAnyPrefix(text, {"plasmodium"}) ||
                      hasAnyPhrase(text, {"p falciparum"}) || containsWord(text, "pf")),
          "malaria_positive");

    addIf(isCoughCold(text), "cough_cold_not_pneumonia");
    addIf(isPneumonia(text), "pneumonia");

    const bool tbScreened =
        hasAnyPrefix(text, {"tubercul"}) || containsWord(text, "ptb") ||
        containsWord(text, "eptb") || containsWord(text, "tb") || containsWord(text, "mtb") ||
        containsWord(text, "tbm") ||
        hasAnyPhrase(text,
                     {"tb screening", "screened for tb", "presumptive mdr tb", "mdr tb", "xdr tb",
                      "presumptive tb", "potts disease", "pott disease", "kochs disease"});
    addIf(tbScreened, "screened_tb");

    const bool herpesNotSti = hasAnyPhrase(
        text, {"herpes zoster", "herpes ophthalmicus", "herpes labialis", "oral herpes"});
    addIf(hasAnyPrefix(text, {"syphilis", "gonorrhea", "gonococcal", "chlamydia", "trichomon",
                              "sexually", "chancroid", "condyloma"}) ||
              (!herpesNotSti && hasAnyPrefix(text, {"herpes"})) || containsWord(text, "sti") ||
              containsWord(text, "stis") || containsWord(text, "std") ||
              containsWord(text, "stds") || containsWord(text, "uds") ||
              containsWord(text, "gud") || containsWord(text, "vds") || containsWord(text, "pid") ||
              containsWord(text, "lgv") ||
              hasAnyPhrase(text, {"genital ulcer",
                                  "genital ulcers",
                                  "genital ulcer disease",
                                  "urethral discharge",
                                  "urethral discharges",
                                  "urethral discharge syndrome",
                                  "vaginal discharge",
                                  "vaginal discharge syndrome",
                                  "pelvic inflammatory disease",
                                  "genital wart",
                                  "genital warts",
                                  "anogenital wart",
                                  "anogenital warts",
                                  "genital herpes",
                                  "herpes simplex",
                                  "inguinal bubo",
                                  "epididymo orchitis",
                                  "ophthalmia neonatorum",
                                  "bacterial vaginosis",
                                  "pubic lice",
                                  "pediculosis pubis"}),
          "stis");

    addIf(containsWord(text, "uti") || containsWord(text, "utis") ||
              hasAnyPrefix(text, {"cystitis", "pyelonephritis", "urosepsis"}) ||
              hasAnyPhrase(text, {"urinary tract infection", "urinary tract infections",
                                  "urinary infection", "urinary tract sepsis"}),
          "uti");

    const bool historyOnly = containsPhrase(text, "dementia due to stroke");
    const bool htnExcluded =
        historyOnly || hasAnyPhrase(text, {"pulmonary hypertension", "portal hypertension",
                                           "ocular hypertension", "intracranial hypertension"});
    addIf(!htnExcluded && (hasAnyPrefix(text, {"hypertens"}) || containsWord(text, "htn") ||
                           containsWord(text, "hbp") ||
                           hasAnyPhrase(text, {"high blood pressure", "high bp", "elevated bp",
                                               "elevated blood pressure", "raised bp",
                                               "raised blood pressure"})),
          "htn");

    const bool dmExcluded = historyOnly || hasAnyPhrase(text, {"diabetes insipidus"});
    addIf(!dmExcluded && (hasAnyPrefix(text, {"diabet", "hyperglyc"}) || containsWord(text, "dm") ||
                          containsWord(text, "t1dm") || containsWord(text, "t2dm") ||
                          containsWord(text, "iddm") || containsWord(text, "niddm") ||
                          containsWord(text, "gdm") || containsWord(text, "dm1") ||
                          containsWord(text, "dm2") || containsWord(text, "dka") ||
                          hasAnyPhrase(text, {"hyperosmolar hyperglycemic"})),
          "dm");

    const bool skinContextExcluded = hasAnyPrefix(text, {"corneal", "mastoid"}) ||
                                     hasAnyPhrase(text, {"oral candidiasis",
                                                         "vaginal candidiasis",
                                                         "vulvo vaginal candidosis",
                                                         "genital wart",
                                                         "genital warts",
                                                         "anogenital wart",
                                                         "anogenital warts",
                                                         "scarlet fever",
                                                         "liver abscess",
                                                         "brain abscess",
                                                         "lung abscess",
                                                         "renal abscess",
                                                         "peritonsillar abscess",
                                                         "retropharyngeal abscess",
                                                         "dental abscess",
                                                         "tooth abscess",
                                                         "periapical abscess",
                                                         "pelvic abscess",
                                                         "tubo ovarian abscess",
                                                         "appendiceal abscess",
                                                         "intra abdominal abscess"});
    const bool skin =
        !skinContextExcluded &&
        (hasAnyPrefix(text, {"dermatit",   "eczema",     "cellulit",    "abscess",     "tinea",
                             "folliculit", "impetigo",   "paronychia",  "onychomycos", "wart",
                             "keloid",     "wound",      "candidiasis", "candidosis",  "scabies",
                             "ringworm",   "urticaria",  "psoriasis",   "pyoderma",    "furuncul",
                             "carbuncl",   "erysipelas", "prurigo",     "pruritus",    "intertrigo",
                             "pityriasis", "vitiligo",   "alopecia",    "tungiasis",   "jigger",
                             "shingles",   "acne"}) ||
         hasAnyPhrase(text,
                      {"skin disease",        "skin diseases",  "skin rash",     "allergic rash",
                       "diaper rash",         "nappy rash",     "napkin rash",   "bed sore",
                       "bed sores",           "bedsore",        "pressure sore", "pressure ulcer",
                       "tropical ulcer",      "skin ulcer",     "leg ulcer",     "healing scar",
                       "healing scars",       "herpes zoster",  "athletes foot", "athlete s foot",
                       "fixed drug eruption", "stevens johnson"}) ||
         hasAnyPrefix(text, {"capitis", "corporis", "pedis"}) || containsWord(text, "corporis") ||
         containsWord(text, "capitis") || containsWord(text, "pedis") ||
         containsWord(text, "scar") || containsWord(text, "scars") || containsWord(text, "boil") ||
         containsWord(text, "boils") || containsWord(text, "rash") || containsWord(text, "rashes"));
    addIf(skin, "skin_diseases");

    addIf(
        hasAnyPrefix(text, {"epilep", "seizure", "convulsion"}) ||
            hasAnyPhrase(text, {"status epilepticus", "grand mal", "petit mal", "tonic clonic"}) ||
            containsWord(text, "fits"),
        "epilepsy");
    addIf(hasAnyPhrase(text, {"cerebral palsy"}) || containsWord(text, "cp"), "cp");
    addIf(hasAnyPrefix(text, {"typhoid", "paratyphoid"}) ||
              hasAnyPhrase(text, {"enteric fever", "salmonella typhi", "s typhi", "widal positive",
                                  "positive widal", "widal reactive"}),
          "typhoid");
    addIf(hasAnyPrefix(text, {"dysentery", "shigell"}) ||
              hasAnyPhrase(text, {"bloody diarrhea", "diarrhea with blood", "bloody stools",
                                  "amoebic dysentery", "amebic dysentery", "bacillary dysentery",
                                  "intestinal amoebiasis", "intestinal amebiasis"}),
          "dysentery");

    // Helper categories used by the selected-cases table.
    addIf(isDiarrhoea(text, diagnosis), "diarrhoea");
    addIf(isMalnutrition(text), "malnutrition");
    addIf(isCardiac(text), "cardiac");

    addIf(isCervicalScreened(text), "cervical_screened");
    addIf(isCervicalDiagnosed(text), "cervical_diagnosed");
    addIf(isCervicalTreated(text), "cervical_treated");

    const bool death = isDeathDiagnosis(text);
    addIf(death, "death");
    addIf(isMaternalDeath(text), "maternal_death");

    return categories;
}

QStringList DiagnosisClassifier::categoriesFor(const QString& diagnosis) {
    static QHash<QString, QStringList> cache;
    static QMutex cacheMutex;
    const QMutexLocker locker(&cacheMutex);
    const auto cached = cache.constFind(diagnosis);
    if (cached != cache.constEnd()) {
        return cached.value();
    }
    const QStringList categories = computeCategoriesFor(diagnosis);
    cache.insert(diagnosis, categories);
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
        report.ailments.append(AilmentRow{.label = label, .counts = {}});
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

        const auto incrementAilment = [&](const QString& key) {
            const qsizetype index = ailmentKeys.indexOf(key);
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
        period.aggregate.ailments.append(AilmentRow{.label = label, .counts = {}});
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
