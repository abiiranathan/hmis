#include "reportengine.hpp"

#include <QDate>
#include <QHash>
#include <QLocale>
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <algorithm>
#include <initializer_list>

namespace {

QString normalizeDiagnosis(const QString& diagnosis) {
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
    text.replace("haemorrhagic", "hemorrhagic");
    text.replace("haemoglobin", "hemoglobin");
    text.replace("haemorrhoid", "hemorrhoid");
    text.replace("oedema", "edema");
    text.replace("foetal", "fetal");
    text.replace("feotal", "fetal");
    text.replace("anaemia", "anemia");
    text.replace("septicaemia", "septicemia");
    text.replace("bacteraemia", "bacteremia");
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

class DiagnosisText {
  public:
    explicit DiagnosisText(const QString& raw)
        : m_raw(raw), m_normalized(normalizeDiagnosis(raw)) {}

    [[nodiscard]] const QString& normalized() const { return m_normalized; }

    [[nodiscard]] bool containsWord(const char* word) const {
        const QLatin1String needle(word);
        if (needle.isEmpty()) {
            return false;
        }
        qsizetype from = 0;
        while (true) {
            const qsizetype pos = m_normalized.indexOf(needle, from, Qt::CaseInsensitive);
            if (pos < 0) {
                return false;
            }
            const qsizetype end = pos + needle.size();
            const bool leftBoundary = (pos == 0) || m_normalized.at(pos - 1) == QLatin1Char(' ');
            const bool rightBoundary =
                (end == m_normalized.size()) || m_normalized.at(end) == QLatin1Char(' ');
            if (leftBoundary && rightBoundary) {
                return true;
            }
            from = pos + 1;
        }
    }

    [[nodiscard]] bool containsWordPrefix(const char* prefix) const {
        const QLatin1String needle(prefix);
        const QStringView text(m_normalized);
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
    [[nodiscard]] bool containsPhrase(const char* phrase) const {
        const QLatin1String needle(phrase);
        if (needle.isEmpty()) {
            return false;
        }
        qsizetype from = 0;
        while (true) {
            const qsizetype pos = m_normalized.indexOf(needle, from, Qt::CaseInsensitive);
            if (pos < 0) {
                return false;
            }
            const qsizetype end = pos + needle.size();
            const bool leftBoundary = (pos == 0) || m_normalized.at(pos - 1) == QLatin1Char(' ');
            const bool rightBoundary =
                (end == m_normalized.size()) || m_normalized.at(end) == QLatin1Char(' ');
            if (leftBoundary && rightBoundary) {
                return true;
            }
            from = pos + 1;
        }
    }

    [[nodiscard]] bool containsExactWordCaseSensitive(const char* word) const {
        const QLatin1String needle(word);
        qsizetype index = 0;
        while ((index = m_raw.indexOf(needle, index, Qt::CaseSensitive)) != -1) {
            const bool leftBoundary = (index == 0) || !m_raw.at(index - 1).isLetterOrNumber();
            const qsizetype afterIndex = index + needle.size();
            const bool rightBoundary =
                (afterIndex >= m_raw.size()) || !m_raw.at(afterIndex).isLetterOrNumber();
            if (leftBoundary && rightBoundary) {
                return true;
            }
            index += needle.size();
        }
        return false;
    }

    [[nodiscard]] bool hasAnyPrefix(std::initializer_list<const char*> prefixes) const {
        return std::any_of(prefixes.begin(), prefixes.end(),
                           [this](const char* prefix) { return containsWordPrefix(prefix); });
    }

    [[nodiscard]] bool hasAnyPhrase(std::initializer_list<const char*> phrases) const {
        return std::any_of(phrases.begin(), phrases.end(),
                           [this](const char* phrase) { return containsPhrase(phrase); });
    }

  private:
    QString m_raw;
    QString m_normalized;
};

class DiagnosisRuleEngine {
  public:
    explicit DiagnosisRuleEngine(const DiagnosisText& text) : m_text(text) {}

  private:
    const DiagnosisText& m_text;

    [[nodiscard]] bool isDeathDiagnosis() const {
        // A fetal death / stillbirth is not counted as an infant, child, or maternal death.
        if (m_text.hasAnyPhrase({"fetal death", "intrauterine fetal death", "stillbirth",
                                 "still birth", "stillborn", "macerated stillbirth",
                                 "fresh stillbirth"}) ||
            m_text.containsWord("iufd") || m_text.containsWord("msb") ||
            m_text.containsWord("fsb")) {
            return false;
        }
        return m_text.hasAnyPrefix({"death", "mortality", "died", "expired"}) ||
               m_text.hasAnyPhrase({"deaths in opd", "demise", "brought in dead", "dead on arrival",
                                    "passed away", "opd bid", "bid opd", "bid case", "early nnd",
                                    "late nnd"}) ||
               m_text.containsWord("doa") || m_text.normalized() == "bid" ||
               m_text.normalized() == "nnd";
    }
    [[nodiscard]] bool isMaternalDeath() const {
        if (!isDeathDiagnosis()) {
            return false;
        }
        return m_text.hasAnyPrefix({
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
               m_text.hasAnyPhrase({"pre eclampsia", "ruptured uterus", "uterine rupture",
                                    "retained placenta", "hellp syndrome"}) ||
               m_text.containsWord("pph") || m_text.containsWord("aph");
    }
    [[nodiscard]] bool isPneumonia() const {
        if (m_text.hasAnyPhrase(
                {"no pneumonia", "no pneumonias", "not pneumonia", "negative for pneumonia"})) {
            return false;
        }
        if (m_text.hasAnyPhrase(
                {"severe acute respiratory infection", "severe acute respiratory infections",
                 "severe pneumonia", "lobar pneumonia", "community acquired pneumonia",
                 "hospital acquired pneumonia", "aspiration pneumonia", "atypical pneumonia",
                 "lower respiratory infection", "lower respiratory tract infection",
                 "lower respiratory tract infections", "chest infection",
                 "acute chest infection"})) {
            return true;
        }
        return m_text.hasAnyPrefix({
                   "pneumonia",
                   "bronchopneumonia",
                   "pneumonitis",
                   "bronchitis",
                   "bronchiolitis",
                   "pneumocystis",
               }) ||
               m_text.containsWord("lrti") || m_text.containsWord("lrtis") ||
               m_text.containsWord("sari") || m_text.containsWord("pcp");
    }
    [[nodiscard]] bool isCoughCold() const {
        if (isPneumonia()) {
            return false;
        }
        const bool coldMatch = m_text.containsWordPrefix("cold") &&
                               !m_text.hasAnyPhrase({"cold abscess", "cold sore", "cold sores"});
        return coldMatch ||
               m_text.hasAnyPrefix({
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
               m_text.hasAnyPhrase({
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
               m_text.containsWord("urti") || m_text.containsWord("urtis") ||
               m_text.containsWord("flu") || m_text.containsWord("ili") ||
               m_text.containsWord("ari");
    }
    [[nodiscard]] bool isDiarrhoea() const {
        if (m_text.hasAnyPhrase({"no diarrhea", "not diarrhea", "negative for diarrhea"})) {
            return false;
        }

        const bool ageNonDiarrhealContext =
            m_text.hasAnyPhrase({"for age", "gestational age", "old age", "bone age", "under age",
                                 "over age", "school age", "mental age"});
        const bool ageGastroenteritis =
            !ageNonDiarrhealContext &&
            (m_text.normalized() == "age" ||
             m_text.hasAnyPhrase({"age with dehydration", "age without dehydration",
                                  "age no dehydration", "age some dehydration",
                                  "age severe dehydration", "severe age", "acute age"}) ||
             m_text.containsExactWordCaseSensitive("AGE"));

        return ageGastroenteritis ||
               m_text.hasAnyPrefix({"diarrhea", "gastroenteritis", "cholera", "dysentery",
                                    "shigell", "rotavir", "giardi", "enterocolitis"}) ||
               m_text.hasAnyPhrase({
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
               m_text.containsWord("awd");
    }
    [[nodiscard]] bool isMalnutrition() const {
        return m_text.hasAnyPrefix({"malnutrit", "malnourish", "undernutrit", "undernourish",
                                    "kwashiorkor", "marasm"}) ||
               m_text.hasAnyPhrase({"protein deficiency", "protein energy malnutrition",
                                    "protein calorie malnutrition", "severe acute malnutrition",
                                    "moderate acute malnutrition", "global acute malnutrition",
                                    "acute malnutrition", "chronic malnutrition",
                                    "failure to thrive", "nutritional edema", "low muac",
                                    "red muac", "yellow muac", "severe wasting",
                                    "moderate wasting"}) ||
               m_text.containsWord("sam") || m_text.containsWord("mam") ||
               m_text.containsWord("pem") || m_text.containsWord("ftt") ||
               m_text.containsWord("stunting") || m_text.containsWord("stunted") ||
               m_text.containsWord("wasting") || m_text.containsWord("wasted") ||
               m_text.containsWord("underweight");
    }
    [[nodiscard]] bool isCardiac() const {
        return m_text.hasAnyPrefix({"cardiac", "heart", "cardiovascular", "myocardial", "angina",
                                    "cardiomyopath", "pericardit", "endocardit", "myocardit",
                                    "arrhythmi"}) ||
               m_text.hasAnyPhrase(
                   {"atrial fibrillation", "rheumatic heart disease", "rheumatic fever",
                    "coronary artery disease", "ischemic heart disease", "ischaemic heart disease",
                    "hypertensive heart disease", "cor pulmonale", "pericardial effusion",
                    "mitral stenosis", "mitral regurgitation", "aortic stenosis",
                    "aortic regurgitation", "acute coronary syndrome", "heart block",
                    "congestive cardiac failure", "congestive heart failure", "cardiac failure",
                    "heart failure"}) ||
               m_text.containsWord("ccf") || m_text.containsWord("chf") ||
               m_text.containsWord("rhd") || m_text.containsWord("ihd") ||
               m_text.containsWord("hhd") || m_text.containsWord("dcm") ||
               m_text.containsWord("ppcm") || m_text.containsWord("afib") ||
               m_text.containsWord("svt") || m_text.containsWord("stemi") ||
               m_text.containsWord("nstemi");
    }
    [[nodiscard]] bool hasCervicalCancerTerm() const {
        return m_text.hasAnyPhrase({"cervical cancer", "ca cervix", "ca cx", "carcinoma of cervix",
                                    "carcinoma of the cervix", "cervical carcinoma",
                                    "cancer of cervix", "cancer of the cervix"});
    }
    [[nodiscard]] bool isCervicalScreened() const {
        return m_text.hasAnyPhrase(
            {"cervical cancer screened", "cervical cancer screening", "cervical cancer screen",
             "screened for cervical cancer", "cervical screening", "ca cervix screening",
             "ca cx screening", "via positive", "via negative", "via screening", "via test",
             "via done", "cervical via", "visual inspection with acetic acid", "pap smear",
             "cervical smear", "hpv screening"});
    }
    [[nodiscard]] bool isCervicalDiagnosed() const {
        if (!hasCervicalCancerTerm()) {
            return false;
        }
        if (m_text.hasAnyPhrase({"negative", "ruled out", "not cervical cancer"})) {
            return false;
        }
        return !m_text.containsWordPrefix("screen") || m_text.containsWordPrefix("positive") ||
               m_text.containsWordPrefix("confirm") || m_text.containsWordPrefix("diagnos");
    }
    [[nodiscard]] bool isCervicalTreated() const {
        const bool cervicalContext =
            hasCervicalCancerTerm() ||
            m_text.hasAnyPhrase({"cervical precancer", "cervical lesion", "via positive"});
        if (!cervicalContext) {
            return false;
        }
        return m_text.hasAnyPrefix({"treat", "therapy", "chemo", "radiat", "surgery", "cryo",
                                    "ablat", "thermocoag", "hysterect"}) ||
               m_text.containsWord("leep") ||
               m_text.hasAnyPhrase({"thermal ablation", "palliative care"});
    }
    [[nodiscard]] bool isMalariaNegated() const {
        return m_text.hasAnyPhrase({"no malaria", "malaria negative", "negative for malaria",
                                    "not malaria", "no mps"}) ||
               m_text.containsWord("negative");
    }

    [[nodiscard]] bool hasMalariaLabTerms() const {
        return m_text.containsWord("mrdt") || m_text.containsWord("mps") ||
               m_text.hasAnyPhrase({"malaria rdt", "bs for mps", "b s for mps", "bs for malaria",
                                    "b s for malaria", "plasmodium falciparum", "p falciparum"});
    }

    [[nodiscard]] bool isMalaria() const {
        const bool terms = m_text.hasAnyPrefix({"malaria"}) ||
                           m_text.hasAnyPhrase(
                               {"malaria in pregnancy", "malaria confirmed", "blackwater fever"}) ||
                           m_text.containsWord("mip") || hasMalariaLabTerms();
        return !isMalariaNegated() && terms;
    }

    [[nodiscard]] bool isMalariaPositive() const {
        return isMalaria() &&
               (m_text.containsWord("confirmed") || m_text.containsWord("positive") ||
                m_text.containsWord("pos") || m_text.hasAnyPrefix({"plasmodium"}) ||
                m_text.hasAnyPhrase({"p falciparum"}) || m_text.containsWord("pf"));
    }

    [[nodiscard]] bool isTbScreened() const {
        return m_text.hasAnyPrefix({"tubercul"}) || m_text.containsWord("ptb") ||
               m_text.containsWord("eptb") || m_text.containsWord("tb") ||
               m_text.containsWord("mtb") || m_text.containsWord("tbm") ||
               m_text.hasAnyPhrase({"tb screening", "screened for tb", "presumptive mdr tb",
                                    "mdr tb", "xdr tb", "presumptive tb", "potts disease",
                                    "pott disease", "kochs disease"});
    }

    [[nodiscard]] bool isSti() const {
        const bool herpesNotSti = m_text.hasAnyPhrase(
            {"herpes zoster", "herpes ophthalmicus", "herpes labialis", "oral herpes"});
        return m_text.hasAnyPrefix({"syphilis", "gonorrhea", "gonococcal", "chlamydia", "trichomon",
                                    "sexually", "chancroid", "condyloma"}) ||
               (!herpesNotSti && m_text.hasAnyPrefix({"herpes"})) || m_text.containsWord("sti") ||
               m_text.containsWord("stis") || m_text.containsWord("std") ||
               m_text.containsWord("stds") || m_text.containsWord("uds") ||
               m_text.containsWord("gud") || m_text.containsWord("vds") ||
               m_text.containsWord("pid") || m_text.containsWord("lgv") ||
               m_text.hasAnyPhrase({"genital ulcer",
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
                                    "pediculosis pubis"});
    }

    [[nodiscard]] bool isUrinaryTractInfection() const {
        return m_text.containsWord("uti") || m_text.containsWord("utis") ||
               m_text.hasAnyPrefix({"cystitis", "pyelonephritis", "urosepsis"}) ||
               m_text.hasAnyPhrase({"urinary tract infection", "urinary tract infections",
                                    "urinary infection", "urinary tract sepsis"});
    }

    [[nodiscard]] bool isHypertension() const {
        const bool historyOnly = m_text.containsPhrase("dementia due to stroke");
        const bool excluded =
            historyOnly ||
            m_text.hasAnyPhrase({"pulmonary hypertension", "portal hypertension",
                                 "ocular hypertension", "intracranial hypertension"});
        return !excluded && (m_text.hasAnyPrefix({"hypertens"}) || m_text.containsWord("htn") ||
                             m_text.containsWord("hbp") ||
                             m_text.hasAnyPhrase({"high blood pressure", "high bp", "elevated bp",
                                                  "elevated blood pressure", "raised bp",
                                                  "raised blood pressure"}));
    }

    [[nodiscard]] bool isDiabetes() const {
        const bool historyOnly = m_text.containsPhrase("dementia due to stroke");
        const bool excluded = historyOnly || m_text.hasAnyPhrase({"diabetes insipidus"});
        return !excluded &&
               (m_text.hasAnyPrefix({"diabet", "hyperglyc"}) || m_text.containsWord("dm") ||
                m_text.containsWord("t1dm") || m_text.containsWord("t2dm") ||
                m_text.containsWord("iddm") || m_text.containsWord("niddm") ||
                m_text.containsWord("gdm") || m_text.containsWord("dm1") ||
                m_text.containsWord("dm2") || m_text.containsWord("dka") ||
                m_text.hasAnyPhrase({"hyperosmolar hyperglycemic"}));
    }

    [[nodiscard]] bool isSkinDisease() const {
        const bool excluded = m_text.hasAnyPrefix({"corneal", "mastoid"}) ||
                              m_text.hasAnyPhrase({"oral candidiasis",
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
        if (excluded) {
            return false;
        }
        return m_text.hasAnyPrefix({"dermatit",    "eczema",     "cellulit", "abscess",
                                    "tinea",       "folliculit", "impetigo", "paronychia",
                                    "onychomycos", "wart",       "keloid",   "wound",
                                    "candidiasis", "candidosis", "scabies",  "ringworm",
                                    "urticaria",   "psoriasis",  "pyoderma", "furuncul",
                                    "carbuncl",    "erysipelas", "prurigo",  "pruritus",
                                    "intertrigo",  "pityriasis", "vitiligo", "alopecia",
                                    "tungiasis",   "jigger",     "shingles", "acne"}) ||
               m_text.hasAnyPhrase(
                   {"skin disease",        "skin diseases",  "skin rash",     "allergic rash",
                    "diaper rash",         "nappy rash",     "napkin rash",   "bed sore",
                    "bed sores",           "bedsore",        "pressure sore", "pressure ulcer",
                    "tropical ulcer",      "skin ulcer",     "leg ulcer",     "healing scar",
                    "healing scars",       "herpes zoster",  "athletes foot", "athlete s foot",
                    "fixed drug eruption", "stevens johnson"}) ||
               m_text.hasAnyPrefix({"capitis", "corporis", "pedis"}) ||
               m_text.containsWord("corporis") || m_text.containsWord("capitis") ||
               m_text.containsWord("pedis") || m_text.containsWord("scar") ||
               m_text.containsWord("scars") || m_text.containsWord("boil") ||
               m_text.containsWord("boils") || m_text.containsWord("rash") ||
               m_text.containsWord("rashes");
    }

    [[nodiscard]] bool isEpilepsy() const {
        return m_text.hasAnyPrefix({"epilep", "seizure", "convulsion"}) ||
               m_text.hasAnyPhrase(
                   {"status epilepticus", "grand mal", "petit mal", "tonic clonic"}) ||
               m_text.containsWord("fits");
    }

    [[nodiscard]] bool isCp() const {
        return m_text.hasAnyPhrase(
                   {"cerebral palsy", "delayed milestones", "developmental delay"}) ||
               m_text.containsWord("cp");
    }

    [[nodiscard]] bool isTyphoid() const {
        return m_text.hasAnyPrefix({"typhoid", "paratyphoid"}) ||
               m_text.hasAnyPhrase({"enteric fever", "salmonella typhi", "s typhi",
                                    "widal positive", "positive widal", "widal reactive"});
    }

    [[nodiscard]] bool isDysentery() const {
        return m_text.hasAnyPrefix({"dysentery", "shigell"}) ||
               m_text.hasAnyPhrase({"bloody diarrhea", "diarrhea with blood", "bloody stools",
                                    "amoebic dysentery", "amebic dysentery", "bacillary dysentery",
                                    "intestinal amoebiasis", "intestinal amebiasis"});
    }

    [[nodiscard]] bool isMeasles() const {
        return m_text.hasAnyPrefix({"measles", "rubeola", "morbilli"});
    }

    [[nodiscard]] bool isMeningitis() const {
        return m_text.hasAnyPrefix({"meningit", "meningococc", "meningoencephalit"}) ||
               m_text.hasAnyPhrase({"bacterial meningitis", "neonatal meningitis",
                                    "viral meningitis", "tb meningitis",
                                    "cryptococcal meningitis"});
    }

    [[nodiscard]] bool isSepsis() const {
        return m_text.hasAnyPrefix({"sepsis", "septic", "bacteremia"}) ||
               m_text.hasAnyPhrase({"blood stream infection", "bloodstream infection",
                                    "systemic infection", "sirs"});
    }

    [[nodiscard]] bool isAnaemia() const {
        return m_text.hasAnyPrefix({"anemia", "anemi"}) ||
               m_text.hasAnyPhrase({"low hemoglobin", "low haemoglobin", "low hb", "hb low",
                                    "reduced hemoglobin", "sickle cell disease",
                                    "sickle cell crisis"});
    }

    [[nodiscard]] bool isAsthmaCopd() const {
        return m_text.hasAnyPrefix({"asthma", "copd", "emphysema", "wheez", "bronchospasm"}) ||
               m_text.hasAnyPhrase({"chronic obstructive pulmonary disease",
                                    "chronic obstructive airway disease",
                                    "chronic respiratory disease", "chronic respiratory diseases",
                                    "reactive airway disease", "chronic bronchitis"});
    }

    [[nodiscard]] bool isFebrileIllness() const {
        return m_text.hasAnyPrefix({"fever", "febrile", "pyrexia", "hyperpyrexia", "dengue",
                                    "chikungunya", "zika", "ebola", "marburg", "lassa", "brucell",
                                    "trypanosom", "covid", "coronavirus", "rickettsi"}) ||
               m_text.containsWord("puo") || isMalaria() || isTyphoid() ||
               isUrinaryTractInfection() || isPneumonia() || isCoughCold() || isMeasles() ||
               isMeningitis() || isSepsis() ||
               m_text.hasAnyPhrase({"yellow fever", "dengue fever", "viral hemorrhagic fever",
                                    "viral hemorrhagic fevers", "viral haemorrhagic fever",
                                    "viral haemorrhagic fevers", "rift valley fever", "plague",
                                    "brucellosis", "relapsing fever", "typhus", "trypanosomiasis",
                                    "sleeping sickness", "infective endocarditis",
                                    "pelvic inflammatory disease", "puerperal sepsis", "covid 19",
                                    "coronavirus disease"});
    }

  public:
    [[nodiscard]] QStringList categories() const {
        const QString& text = m_text.normalized();
        QStringList categories;
        if (text.isEmpty() || text == "none") {
            return categories;
        }

        const auto addIf = [&](bool condition, const char* key) {
            if (condition) {
                const QString keyString = QString::fromLatin1(key);
                if (!categories.contains(keyString)) {
                    categories << keyString;
                }
            }
        };

        addIf(isFebrileIllness(), "fevers");
        addIf(isMalaria() || hasMalariaLabTerms() || m_text.hasAnyPrefix({"malaria"}),
              "tested_malaria");
        addIf(isMalariaPositive(), "malaria_positive");
        addIf(isCoughCold(), "cough_cold_not_pneumonia");
        addIf(isPneumonia(), "pneumonia");
        addIf(isTbScreened(), "screened_tb");
        addIf(isSti(), "stis");
        addIf(isUrinaryTractInfection(), "uti");
        addIf(isHypertension(), "htn");
        addIf(isDiabetes(), "dm");
        addIf(isSkinDisease(), "skin_diseases");
        addIf(isEpilepsy(), "epilepsy");
        addIf(isCp(), "cp");
        addIf(isTyphoid(), "typhoid");
        addIf(isDysentery(), "dysentery");
        addIf(isDiarrhoea(), "diarrhoea");
        addIf(isMalnutrition(), "malnutrition");
        addIf(isAnaemia(), "anaemia");
        addIf(isAsthmaCopd(), "asthma_copd");

        addIf(isCardiac(), "cardiac");
        addIf(isCervicalScreened(), "cervical_screened");
        addIf(isCervicalDiagnosed(), "cervical_diagnosed");
        addIf(isCervicalTreated(), "cervical_treated");
        addIf(isDeathDiagnosis(), "death");
        addIf(isMaternalDeath(), "maternal_death");

        return categories;
    }
};

struct AilmentDefinition {
    const char* key;
    const char* label;
};

const QList<AilmentDefinition>& ailmentDefinitions() {
    static const QList<AilmentDefinition> definitions = {
        {.key = "fevers", .label = "FEVERS"},
        {.key = "tested_malaria", .label = "TESTED MALARIA"},
        {.key = "malaria_positive", .label = "MALARIA POSITIVE"},
        {.key = "cough_cold_not_pneumonia", .label = "COUGH/COLD NOT PNEUMONIA"},
        {.key = "pneumonia", .label = "PNEUMONIA"},
        {.key = "screened_tb", .label = "SCREENED FOR TB"},
        {.key = "stis", .label = "STIS"},
        {.key = "uti", .label = "UTI"},
        {.key = "htn", .label = "HTN"},
        {.key = "dm", .label = "DM"},
        {.key = "skin_diseases", .label = "SKIN DISEASES"},
        {.key = "epilepsy", .label = "EPILEPSY"},
        {.key = "cp", .label = "CP"},
        {.key = "typhoid", .label = "TYPHOID"},
        {.key = "dysentery", .label = "DYSENTERY"},
        {.key = "diarrhoea", .label = "DIARRHOEA"},
        {.key = "malnutrition", .label = "MALNUTRITION"},
        {.key = "anaemia", .label = "ANAEMIA"},
        {.key = "asthma_copd", .label = "ASTHMA/COPD"},
    };
    return definitions;
}

enum class SelectedCaseIndex : std::uint8_t {
    ChildrenServed = 0,
    ChildPneumonia,
    ChildDiarrhoea,
    ChildMalnutrition,
    ChildUrti,
    ChildMalaria,
    AdultHypertension,
    AdultCardiac,
    CervicalScreened,
    CervicalDiagnosed,
    CervicalTreated,
    InfantDeaths,
    ChildDeaths,
    MaternalDeaths,
};

constexpr int selectedIndex(SelectedCaseIndex index) { return static_cast<int>(index); }

QStringList selectedCaseLabels() {
    return {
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
}

void addAgeSexMatrix(AgeSexMatrix& destination, const AgeSexMatrix& source) {
    for (int age = 0; age < REPORT_AGE_GROUP_COUNT; ++age) {
        destination.counts[static_cast<std::size_t>(age)][0] +=
            source.counts[static_cast<std::size_t>(age)][0];
        destination.counts[static_cast<std::size_t>(age)][1] +=
            source.counts[static_cast<std::size_t>(age)][1];
    }
}

class ConsultationReportBuilder {
  public:
    ConsultationReportBuilder(const HMISData& rows, const ReferralData& referrals, int year,
                              int month)
        : m_rows(rows), m_referrals(referrals), m_year(year), m_month(month) {
        const QStringList keys = DiagnosisClassifier::ailmentKeys();
        for (int i = 0; i < keys.size(); ++i) {
            m_ailmentIndex.insert(keys.at(i), i);
        }
    }

    ConsultationReportData build() {
        initializeReport();
        for (const HMISRow& row : m_rows) {
            processRow(row);
        }
        addReferrals();
        return m_report;
    }

  private:
    void initializeReport() {
        m_report.year = m_year;
        m_report.month = m_month;
        for (const QString& label : DiagnosisClassifier::ailmentLabels()) {
            m_report.ailments.append(AilmentRow{.label = label, .counts = {}});
        }
        for (const QString& label : selectedCaseLabels()) {
            m_report.selectedCases.append(SelectedCaseRow{.label = label, .count = 0});
        }
    }

    void incrementSelected(SelectedCaseIndex index) {
        m_report.selectedCases[selectedIndex(index)].count++;
    }

    QSet<QString> categoriesForRow(const HMISRow& row) {
        QSet<QString> matched;
        for (const QString& diagnosis : row.diagnoses) {
            const QString trimmed = diagnosis.trimmed();
            if (trimmed.isEmpty() || trimmed.compare("None", Qt::CaseInsensitive) == 0) {
                continue;
            }
            auto it = m_categoryCache.find(trimmed);
            if (it == m_categoryCache.end()) {
                it = m_categoryCache.insert(trimmed, DiagnosisClassifier::categoriesFor(trimmed));
            }
            for (const QString& category : it.value()) {
                matched.insert(category);
            }
        }
        return matched;
    }

    void recordAilments(const QSet<QString>& matched, ReportAgeGroup age, const QString& sex) {
        for (auto it = m_ailmentIndex.cbegin(); it != m_ailmentIndex.cend(); ++it) {
            if (matched.contains(it.key())) {
                m_report.ailments[it.value()].counts.add(age, sex);
            }
        }
    }

    void recordSelectedCases(const QSet<QString>& matched, ReportAgeGroup age, int ageIndex,
                             bool female) {
        const bool childUnderFive = ageIndex <= static_cast<int>(ReportAgeGroup::FiveYears);
        const bool adult = age == ReportAgeGroup::TwentyYearsAndAbove;
        if (childUnderFive) {
            incrementSelected(SelectedCaseIndex::ChildrenServed);
            if (matched.contains(QStringLiteral("pneumonia"))) {
                incrementSelected(SelectedCaseIndex::ChildPneumonia);
            }
            if (matched.contains(QStringLiteral("diarrhoea"))) {
                incrementSelected(SelectedCaseIndex::ChildDiarrhoea);
            }
            if (matched.contains(QStringLiteral("malnutrition"))) {
                incrementSelected(SelectedCaseIndex::ChildMalnutrition);
            }
            if (matched.contains(QStringLiteral("cough_cold_not_pneumonia"))) {
                incrementSelected(SelectedCaseIndex::ChildUrti);
            }
            if (matched.contains(QStringLiteral("tested_malaria"))) {
                incrementSelected(SelectedCaseIndex::ChildMalaria);
            }
        }
        if (adult) {
            if (matched.contains(QStringLiteral("htn"))) {
                incrementSelected(SelectedCaseIndex::AdultHypertension);
            }
            if (matched.contains(QStringLiteral("cardiac"))) {
                incrementSelected(SelectedCaseIndex::AdultCardiac);
            }
        }
        if (female) {
            if (matched.contains(QStringLiteral("cervical_screened"))) {
                incrementSelected(SelectedCaseIndex::CervicalScreened);
            }
            if (matched.contains(QStringLiteral("cervical_diagnosed"))) {
                incrementSelected(SelectedCaseIndex::CervicalDiagnosed);
            }
            if (matched.contains(QStringLiteral("cervical_treated"))) {
                incrementSelected(SelectedCaseIndex::CervicalTreated);
            }
        }
        if (matched.contains(QStringLiteral("death"))) {
            if (age == ReportAgeGroup::ZeroTo28Days) {
                incrementSelected(SelectedCaseIndex::InfantDeaths);
            }
            if (age == ReportAgeGroup::Days29To4Years || age == ReportAgeGroup::FiveYears) {
                incrementSelected(SelectedCaseIndex::ChildDeaths);
            }
        }
        if (female && matched.contains(QStringLiteral("maternal_death"))) {
            incrementSelected(SelectedCaseIndex::MaternalDeaths);
        }
    }

    void processRow(const HMISRow& row) {
        m_report.attendance.total++;
        const auto ageOpt = reportAgeGroupFromCategory(row.ageCategory);
        if (!ageOpt.has_value()) {
            return;
        }
        const ReportAgeGroup age = *ageOpt;
        const int ageIndex = static_cast<int>(age);
        reportAgeSex(age, row.sex);
        if (row.newAttendance.compare("NO", Qt::CaseInsensitive) == 0) {
            m_report.reattendances.add(age, row.sex);
        }

        const QSet<QString> matched = categoriesForRow(row);
        recordAilments(matched, age, row.sex);
        const bool female = row.sex.compare("Female", Qt::CaseInsensitive) == 0;
        recordSelectedCases(matched, age, ageIndex, female);
    }

    void reportAgeSex(ReportAgeGroup age, const QString& sex) {
        m_report.attendance.bySex.add(age, sex);
    }

    void addReferrals() {
        QMap<QString, AgeSexMatrix> referralsByDestination;
        for (const ReferralRow& referral : m_referrals) {
            const auto ageOpt = reportAgeGroupFromCategory(referral.ageCategory);
            if (!ageOpt.has_value()) {
                continue;
            }
            const QString destination = referral.referredTo.trimmed().isEmpty()
                                            ? QStringLiteral("Not specified")
                                            : referral.referredTo.trimmed();
            m_report.referrals.counts.add(*ageOpt, referral.sex);
            referralsByDestination[destination].add(*ageOpt, referral.sex);
        }
        for (auto it = referralsByDestination.cbegin(); it != referralsByDestination.cend(); ++it) {
            m_report.referrals.byDestination.append(
                ReferralDestinationRow{.destination = it.key(), .counts = it.value()});
        }
        std::sort(m_report.referrals.byDestination.begin(), m_report.referrals.byDestination.end(),
                  [](const ReferralDestinationRow& left, const ReferralDestinationRow& right) {
                      if (left.counts.total() != right.counts.total()) {
                          return left.counts.total() > right.counts.total();
                      }
                      return left.destination.compare(right.destination, Qt::CaseInsensitive) < 0;
                  });
    }

    const HMISData& m_rows;
    const ReferralData& m_referrals;
    int m_year = 0;
    int m_month = 0;
    QHash<QString, int> m_ailmentIndex;
    QHash<QString, QStringList> m_categoryCache;
    ConsultationReportData m_report;
};

class PeriodReportAggregator {
  public:
    PeriodReportAggregator(const QList<ConsultationReportData>& monthly, int year, int startMonth,
                           int endMonth, bool annual)
        : m_monthly(monthly),
          m_year(year),
          m_startMonth(startMonth),
          m_endMonth(endMonth),
          m_annual(annual) {}

    PeriodReportData build() {
        PeriodReportData period;
        period.year = m_year;
        period.startMonth = m_startMonth;
        period.endMonth = m_endMonth;
        period.annual = m_annual;
        period.monthly = m_monthly;
        period.aggregate.year = m_year;
        period.aggregate.month = m_endMonth;

        initializeAggregate(period);
        aggregateMonths(period);
        finalizeReferrals(period);
        return period;
    }

  private:
    void initializeAggregate(PeriodReportData& period) const {
        QStringList selectedLabels;
        if (!m_monthly.isEmpty()) {
            for (const SelectedCaseRow& row : m_monthly.first().selectedCases) {
                selectedLabels << row.label;
            }
        }
        for (const QString& label : selectedLabels) {
            period.aggregate.selectedCases.append(SelectedCaseRow{.label = label, .count = 0});
        }
        for (const QString& label : DiagnosisClassifier::ailmentLabels()) {
            period.aggregate.ailments.append(AilmentRow{.label = label, .counts = {}});
        }
    }

    void aggregateMonths(PeriodReportData& period) {
        for (const ConsultationReportData& monthReport : m_monthly) {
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
                addAgeSexMatrix(period.aggregate.ailments[i].counts,
                                monthReport.ailments[i].counts);
            }
            addAgeSexMatrix(period.aggregate.referrals.counts, monthReport.referrals.counts);
            for (const ReferralDestinationRow& row : monthReport.referrals.byDestination) {
                addAgeSexMatrix(m_referralDestinations[row.destination], row.counts);
            }
        }
    }

    void finalizeReferrals(PeriodReportData& period) {
        for (auto it = m_referralDestinations.cbegin(); it != m_referralDestinations.cend(); ++it) {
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
    }

    const QList<ConsultationReportData>& m_monthly;
    int m_year = 0;
    int m_startMonth = 0;
    int m_endMonth = 0;
    bool m_annual = false;
    QMap<QString, AgeSexMatrix> m_referralDestinations;
};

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
    return normalizeDiagnosis(diagnosis);
}

QStringList DiagnosisClassifier::categoriesFor(const QString& diagnosis) {
    static QHash<QString, QStringList> cache;
    static QMutex cacheMutex;
    const QMutexLocker locker(&cacheMutex);
    const auto cached = cache.constFind(diagnosis);
    if (cached != cache.constEnd()) {
        return cached.value();
    }
    const DiagnosisText text(diagnosis);
    const DiagnosisRuleEngine engine(text);
    const QStringList categories = engine.categories();
    cache.insert(diagnosis, categories);
    return categories;
}

bool DiagnosisClassifier::matches(const QString& diagnosis, const QString& categoryKey) {
    return categoriesFor(diagnosis).contains(categoryKey);
}

QStringList DiagnosisClassifier::ailmentKeys() {
    QStringList keys;
    const auto& definitions = ailmentDefinitions();
    keys.reserve(definitions.size());
    for (const AilmentDefinition& definition : definitions) {
        keys << QString::fromLatin1(definition.key);
    }
    return keys;
}

QStringList DiagnosisClassifier::ailmentLabels() {
    QStringList labels;
    const auto& definitions = ailmentDefinitions();
    labels.reserve(definitions.size());
    for (const AilmentDefinition& definition : definitions) {
        labels << QString::fromLatin1(definition.label);
    }
    return labels;
}

ConsultationReportData buildConsultationReport(const HMISData& rows, int year, int month) {
    return buildConsultationReport(rows, ReferralData{}, year, month);
}

ConsultationReportData buildConsultationReport(const HMISData& rows, const ReferralData& referrals,
                                               int year, int month) {
    return ConsultationReportBuilder(rows, referrals, year, month).build();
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
    return PeriodReportAggregator(monthly, year, startMonth, endMonth, annual).build();
}
