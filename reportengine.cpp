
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
    text.replace("malaria +", "malaria positive ");
    text.replace("mrdt+", "mrdt positive ");
    text.replace("mrdt +", "mrdt positive ");
    text.replace("rdt+", "rdt positive ");
    text.replace("rdt +", "rdt positive ");
    text.replace("mps+", "mps positive ");
    text.replace("mps +", "mps positive ");
    text.replace("bs+", "bs positive ");
    text.replace("bs +", "bs positive ");
    text.replace("widal+", "widal positive ");
    text.replace("widal +", "widal positive ");
    text.replace("via+", "via positive ");
    text.replace("via +", "via positive ");
    text.replace("via-", "via negative ");
    text.replace("via -", "via negative ");
    text.replace("afb+", "afb positive ");
    text.replace("afb +", "afb positive ");

    // Normalize common spelling / OCR variants present in live OPD / HMIS databases.
    text.replace("diarrhoea", "diarrhea");
    text.replace("diarhoea", "diarrhea");
    text.replace("diarhea", "diarrhea");
    text.replace("diarroea", "diarrhea");
    text.replace("diahorrea", "diarrhea");
    text.replace("diarrhoae", "diarrhea");
    text.replace("diahrea", "diarrhea");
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
    text.replace("gonorrhoe", "gonorrhea");
    text.replace("conjuctivitis", "conjunctivitis");
    text.replace("conjuntivitis", "conjunctivitis");
    text.replace("haemorrhage", "hemorrhage");
    text.replace("haemorrhagic", "hemorrhagic");
    text.replace("hemorrhag", "hemorrhag");
    text.replace("haemoglobin", "hemoglobin");
    text.replace("haemorrhoid", "hemorrhoid");
    text.replace("haemophilia", "hemophilia");
    text.replace("haemophillia", "hemophilia");
    text.replace("haematuria", "hematuria");
    text.replace("haematological", "hematological");
    text.replace("haematologic", "hematologic");
    text.replace("oedema", "edema");
    text.replace("lympoedema", "lymphedema");
    text.replace("lymphoedema", "lymphedema");
    text.replace("foetal", "fetal");
    text.replace("feotal", "fetal");
    text.replace("anaemia", "anemia");
    text.replace("anaemic", "anemic");
    text.replace("septicaemia", "septicemia");
    text.replace("bacteraemia", "bacteremia");
    text.replace("paediatric", "pediatric");
    text.replace("hyperglycaemia", "hyperglycemia");
    text.replace("hypoglycaemia", "hypoglycemia");
    text.replace("hypoxaemia", "hypoxemia");
    text.replace("dysmenorrhoea", "dysmenorrhea");
    text.replace("amenorrhoea", "amenorrhea");
    text.replace("leucorrhoea", "leukorrhea");
    text.replace("leukorrhoea", "leukorrhea");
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
    text.replace("bronchilitis", "bronchiolitis");
    text.replace("dermatits", "dermatitis");
    text.replace("cellulits", "cellulitis");
    text.replace("abcess", "abscess");
    text.replace("scabbies", "scabies");
    text.replace("tonsilopharyngitis", "tonsillopharyngitis");
    text.replace("tonsilitis", "tonsillitis");
    text.replace("meningits", "meningitis");
    text.replace("sinusits", "sinusitis");
    text.replace("rhinits", "rhinitis");
    text.replace("otits", "otitis");
    text.replace("gastrits", "gastritis");
    text.replace("pharyngits", "pharyngitis");
    text.replace("cholesystitis", "cholecystitis");
    text.replace("ischaemic", "ischemic");
    text.replace("opthalmia", "ophthalmia");
    text.replace("opthalmic", "ophthalmic");
    text.replace("tumours", "tumors");
    text.replace("tumour", "tumor");
    text.replace("refampicin", "rifampicin");
    text.replace("leishmanlasis", "leishmaniasis");
    text.replace("leishmaniaisis", "leishmaniasis");
    text.replace("schistomiasis", "schistosomiasis");
    text.replace("onchocerchiasis", "onchocerciasis");
    text.replace("circumcission", "circumcision");
    text.replace("epixtasis", "epistaxis");
    text.replace("glacoma", "glaucoma");
    text.replace("cateract", "cataract");
    text.replace("bipoalar", "bipolar");
    text.replace("disoders", "disorders");
    text.replace("goitre", "goiter");
    text.replace("labour", "labor");
    text.replace("cardiovascularaccident", "cardiovascular accident");
    text.replace("cerebrovascularaccident", "cerebrovascular accident");
    text.replace("helmithiasis", "helminthiasis");
    text.replace("thalassaemia", "thalassemia");
    text.replace("leukaemia", "leukemia");
    text.replace("oestrogen", "estrogen");
    text.replace("oesophageal", "esophageal");
    text.replace("oesophagitis", "esophagitis");
    text.replace("gynaecolog", "gynecolog");
    text.replace("orthopaedic", "orthopedic");
    text.replace("amoebic", "amebic");
    text.replace("amoebiasis", "amebiasis");
    text.replace("paronychya", "paronychia");
    text.replace("mastoditis", "mastoiditis");
    text.replace("vertgo", "vertigo");
    text.replace("tinitus", "tinnitus");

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

QString compactDiagnosisKey(const QString& diagnosis) {
    const QString normalized = normalizeDiagnosis(diagnosis);
    QString compact;
    compact.reserve(normalized.size());
    for (const QChar ch : normalized) {
        if (ch.isLetterOrNumber()) {
            compact.append(ch);
        }
    }
    return compact;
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

    [[nodiscard]] bool hasAnyWord(std::initializer_list<const char*> words) const {
        return std::any_of(words.begin(), words.end(),
                           [this](const char* word) { return containsWord(word); });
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

QStringList preferredHmisRows(const QString& compactDiagnosis) {
    static const QHash<QString, QStringList> aliases = [] {
        const auto add = [](QHash<QString, QStringList>& map, const char* raw,
                            std::initializer_list<const char*> targets) {
            QStringList values;
            for (const char* target : targets) {
                values << QString::fromLatin1(target);
            }
            map.insert(compactDiagnosisKey(QString::fromLatin1(raw)), values);
        };
        QHash<QString, QStringList> map;

        // Epidemic-prone diseases
        add(map, "Suspected Malaria", {"Suspected Malaria (fever)"});
        add(map, "Uncomplicated Malaria", {"Suspected Malaria (fever)"});
        add(map, "Severe Malaria", {"Malaria confirmed (B/S & RDT)"});
        add(map, "Cerebral Malaria", {"Malaria confirmed (B/S & RDT)"});
        add(map, "Malaria Confirmed", {"Malaria confirmed (B/S & RDT)"});
        add(map, "Malaria positive", {"Malaria confirmed (B/S & RDT)"});
        add(map, "MRDT positive", {"Malaria confirmed (B/S & RDT)"});
        add(map, "RDT positive", {"Malaria confirmed (B/S & RDT)"});
        add(map, "BS positive", {"Malaria confirmed (B/S & RDT)"});
        add(map, "MPS positive", {"Malaria confirmed (B/S & RDT)"});
        add(map, "AFP", {"Acute Flaccid Paralysis"});
        add(map, "Polio", {"Acute Flaccid Paralysis"});
        add(map, "Poliomyelitis", {"Acute Flaccid Paralysis"});
        add(map, "Dog bite", {"Animal Bites (suspected rabies)"});
        add(map, "Suspected Rabies", {"Animal Bites (suspected rabies)"});
        add(map, "Rabies", {"Animal Bites (suspected rabies)"});
        add(map, "Bacillary Dysentery", {"Dysentery"});
        add(map, "Amoebic Dysentery", {"Dysentery"});
        add(map, "Dracunculiasis", {"Guinea Worm"});
        add(map, "Rubeola", {"Measles"});
        add(map, "Morbilli", {"Measles"});
        add(map, "Ebola", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Marburg", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Lassa Fever", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Dengue Fever", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Dengue", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Rift Valley Fever", {"Other Viral Haemorrhagic Fevers"});
        add(map, "Crimean Congo Haemorrhagic Fever", {"Other Viral Haemorrhagic Fevers"});
        add(map, "SARI", {"Severe Acute Respiratory Infection (SARI)"});
        add(map, "AEFI", {"Adverse Events Following Immunization (AEFI) - Non Serious"});
        add(map, "AEFI Serious", {"Adverse Events Following Immunization (AEFI) - Serious"});
        add(map, "AEFI Non Serious",
            {"Adverse Events Following Immunization (AEFI) - Non Serious"});
        add(map, "Enteric Fever", {"Typhoid Fever"});
        add(map, "Paratyphoid Fever", {"Typhoid Fever"});
        add(map, "Typhoid", {"Typhoid Fever"});
        add(map, "Presumptive MDR TB cases", {"Rifampicin resistant TB cases"});
        add(map, "MDR TB", {"Rifampicin resistant TB cases"});
        add(map, "RR TB", {"Rifampicin resistant TB cases"});
        add(map, "XDR TB", {"Rifampicin resistant TB cases"});
        add(map, "Refampicin resistant TB cases", {"Rifampicin resistant TB cases"});
        add(map, "Other Emerging infectious Diseases",
            {"Other Emerging infectious Diseases e.g. Influenza like Illness (ILI), SARS"});
        add(map, "Influenza like illness",
            {"Other Emerging infectious Diseases e.g. Influenza like Illness (ILI), SARS"});
        add(map, "ILI",
            {"Other Emerging infectious Diseases e.g. Influenza like Illness (ILI), SARS"});
        add(map, "SARS",
            {"Other Emerging infectious Diseases e.g. Influenza like Illness (ILI), SARS"});
        add(map, "COVID19", {"Covid-19"});
        add(map, "Coronavirus", {"Covid-19"});
        add(map, "SARS-CoV-2", {"Covid-19"});

        // Other infectious / communicable diseases
        add(map, "Diarrhoea", {"Diarrhoea - Acute"});
        add(map, "Acute Diarrhoea", {"Diarrhoea - Acute"});
        add(map, "Acute Watery Diarrhoea", {"Diarrhoea - Acute"});
        add(map, "Watery Diarrhoea", {"Diarrhoea - Acute"});
        add(map, "Acute Gastroenteritis", {"Diarrhoea - Acute"});
        add(map, "Gastroenteritis", {"Diarrhoea - Acute"});
        add(map, "Chronic Diarrhoea", {"Diarrhoea - Persistent"});
        add(map, "Persistent Diarrhoea", {"Diarrhoea - Persistent"});
        add(map, "Sexually Transimted Infection due to SGBV",
            {"Sexually Transmitted Infection due to Sexual Gender Based Violence"});
        add(map, "STI due to SGBV",
            {"Sexually Transmitted Infection due to Sexual Gender Based Violence"});
        add(map, "STI due to GBV",
            {"Sexually Transmitted Infection due to Sexual Gender Based Violence"});
        add(map, "Infective Gonorrhoea", {"Urethral discharges"});
        add(map, "Gonorrhoea", {"Urethral discharges"});
        add(map, "Gonorrhea", {"Urethral discharges"});
        add(map, "Gonococcal urethritis", {"Urethral discharges"});
        add(map, "Gonococcal genital urinary infection", {"Urethral discharges"});
        add(map, "Non-specific urethritis", {"Urethral discharges"});
        add(map, "Non-gonococcal urethritis", {"Urethral discharges"});
        add(map, "Urethritis", {"Urethral discharges"});
        add(map, "Urethral Discharge Syndrome", {"Urethral discharges"});
        add(map, "Vaginal discharge", {"Other Sexually Transmitted Infections"});
        add(map, "Vaginal Discharge Syndrome", {"Other Sexually Transmitted Infections"});
        add(map, "Cervicitis", {"Other Sexually Transmitted Infections"});
        add(map, "Bacterial vaginosis", {"Other Sexually Transmitted Infections"});
        add(map, "Vaginal Candidiasis", {"Other Sexually Transmitted Infections"});
        add(map, "Vulvovaginal Candidiasis", {"Other Sexually Transmitted Infections"});
        add(map, "Chlamydia", {"Other Sexually Transmitted Infections"});
        add(map, "Trichomoniasis", {"Other Sexually Transmitted Infections"});
        add(map, "Genital Warts", {"Other Sexually Transmitted Infections"});
        add(map, "Condyloma Acuminata", {"Other Sexually Transmitted Infections"});
        add(map, "Syphilis", {"Genital ulcers"});
        add(map, "Chancroid", {"Genital ulcers"});
        add(map, "Herpes simplex", {"Genital ulcers"});
        add(map, "Genital Herpes", {"Genital ulcers"});
        add(map, "Genital Ulcer Disease", {"Genital ulcers"});
        add(map, "PID", {"Pelvic Inflammatory Disease (PID)"});
        add(map, "UTI", {"Urinary Tract Infections (UTI)"});
        add(map, "Urinary Tract Infection", {"Urinary Tract Infections (UTI)"});
        add(map, "UTI in Pregnancy", {"Urinary Tract Infections (UTI)"});
        add(map, "Cystitis", {"Urinary Tract Infections (UTI)"});
        add(map, "Pyelonephritis", {"Urinary Tract Infections (UTI)"});
        add(map, "Helminthiasis", {"Intestinal Worms"});
        add(map, "helmithiasis", {"Intestinal Worms"});
        add(map, "Ascariasis", {"Intestinal Worms"});
        add(map, "Hookworm", {"Intestinal Worms"});
        add(map, "Taeniasis", {"Intestinal Worms"});
        add(map, "Strongyloidiasis", {"Intestinal Worms"});
        add(map, "Enterobiasis", {"Intestinal Worms"});
        add(map, "Trichuriasis", {"Intestinal Worms"});
        add(map, "Acute Upper Respiratory Infection", {"Cough or cold - No pneumonia"});
        add(map, "Upper Respiratory Tract Infection", {"Cough or cold - No pneumonia"});
        add(map, "URTI", {"Cough or cold - No pneumonia"});
        add(map, "Allergic Cough", {"Cough or cold - No pneumonia"});
        add(map, "Common cold disorder", {"Cough or cold - No pneumonia"});
        add(map, "Common cold", {"Cough or cold - No pneumonia"});
        add(map, "Coryza", {"Cough or cold - No pneumonia"});
        add(map, "Pharyngitis", {"Cough or cold - No pneumonia"});
        add(map, "Sore throat", {"Cough or cold - No pneumonia"});
        add(map, "Cough", {"Cough or cold - No pneumonia"});
        add(map, "Lower respiratory tract infection", {"Pneumonia"});
        add(map, "LRTI", {"Pneumonia"});
        add(map, "Bronchiolitis", {"Pneumonia"});
        add(map, "Bronchopneumonia", {"Pneumonia"});
        add(map, "Acute Bronchitis", {"Pneumonia"});
        add(map, "Community Acquired Pneumonia", {"Pneumonia"});
        add(map, "Lobar Pneumonia", {"Pneumonia"});
        add(map, "Aspiration Pneumonia", {"Pneumonia"});
        add(map, "Atopic Dermatitis", {"Skin Diseases"});
        add(map, "Allergic dermatitis", {"Skin Diseases"});
        add(map, "Contact dermatitis", {"Skin Diseases"});
        add(map, "Seborrheic dermatitis", {"Skin Diseases"});
        add(map, "Eczema", {"Skin Diseases"});
        add(map, "Cellulitis", {"Skin Diseases"});
        add(map, "Abscess", {"Skin Diseases"});
        add(map, "ABSCESS", {"Skin Diseases"});
        add(map, "Furuncle", {"Skin Diseases"});
        add(map, "Carbuncle", {"Skin Diseases"});
        add(map, "Boil", {"Skin Diseases"});
        add(map, "Folliculitis", {"Skin Diseases"});
        add(map, "Erysipelas", {"Skin Diseases"});
        add(map, "Pyoderma", {"Skin Diseases"});
        add(map, "Tinea corporis", {"Skin Diseases"});
        add(map, "Tinea capitis", {"Skin Diseases"});
        add(map, "Tinea pedis", {"Skin Diseases"});
        add(map, "Tinea cruris", {"Skin Diseases"});
        add(map, "Tinea versicolor", {"Skin Diseases"});
        add(map, "Ringworm", {"Skin Diseases"});
        add(map, "Onychomycosis", {"Skin Diseases"});
        add(map, "Impetigo", {"Skin Diseases"});
        add(map, "Scabies", {"Skin Diseases"});
        add(map, "Urticaria", {"Skin Diseases"});
        add(map, "Psoriasis", {"Skin Diseases"});
        add(map, "Herpes Zoster", {"Skin Diseases"});
        add(map, "Shingles", {"Skin Diseases"});
        add(map, "Paronychia", {"Skin Diseases"});
        add(map, "Keloid", {"Skin Diseases"});
        add(map, "Acne", {"Skin Diseases"});
        add(map, "Tungiasis", {"Skin Diseases"});
        add(map, "Wounds", {"Skin Diseases"});
        add(map, "Tetanus", {"Tetanus (over 28 days)"});
        add(map, "Trypanosomiasis", {"Sleeping sickness"});
        add(map, "SSI", {"Surgical Site Infections(SSI)"});
        add(map, "Post operative wound infection", {"Surgical Site Infections(SSI)"});

        // Neonatal diseases
        add(map, "Early Neonatal Sepsis", {"Neonatal Sepsis (0-7days)"});
        add(map, "Late Neonatal Sepsis", {"Neonatal Sepsis (8-28days)"});
        add(map, "Neonatal Sepsis", {"Neonatal Sepsis (0-7days)"});
        add(map, "Early Neonatal Pneumonia", {"Neonatal Pneumonia (0-7days)"});
        add(map, "Late Neonatal Pneumonia", {"Neonatal Pneumonia(8-28days)"});
        add(map, "Neonatal Pneumonia", {"Neonatal Pneumonia (0-7days)"});
        add(map, "Birth Asphyxia", {"Other Neonatal Conditions"});
        add(map, "Prematurity", {"Other Neonatal Conditions"});
        add(map, "Preterm baby", {"Other Neonatal Conditions"});
        add(map, "Low Birth Weight", {"Other Neonatal Conditions"});
        add(map, "Omphalitis", {"Other Neonatal Conditions"});
        add(map, "Cord Sepsis", {"Other Neonatal Conditions"});
        add(map, "Neonatal Respiratory Distress Syndrome", {"Other Neonatal Conditions"});
        add(map, "Premature baby(as a Condition for management)", {"Other Neonatal Conditions"});

        // Non-communicable diseases / haematology / GI
        add(map, "Sickle Cell Anaemia", {"Sickle Cell Anaemia - Known"});
        add(map, "Sickle Cell Disease", {"Sickle Cell Anaemia - Known"});
        add(map, "Sickle cell crisis", {"Sickle Cell Anaemia - Known"});
        add(map, "Known Sickler", {"Sickle Cell Anaemia - Known"});
        add(map, "SCD", {"Sickle Cell Anaemia - Known"});
        add(map, "Other types of anaemia", {"Other Haemoglobinopathies"});
        add(map, "Anaemia", {"Other Haemoglobinopathies"});
        add(map, "Anemia", {"Other Haemoglobinopathies"});
        add(map, "Severe Anaemia", {"Other Haemoglobinopathies"});
        add(map, "Iron Deficiency Anaemia", {"Other Haemoglobinopathies"});
        add(map, "Low HB", {"Other Haemoglobinopathies"});
        add(map, "Thalassemia", {"Other Haemoglobinopathies"});
        add(map, "Gastritis", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Peptic Ulcer Disease", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "PUD", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "GERD", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Gastroesophageal Reflux Disease", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Dyspepsia", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Constipation", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Hemorrhoids", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Piles", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Irritable Bowel Syndrome", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "IBS", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Appendicitis", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Intestinal Obstruction", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Cholecystitis", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Cholelithiasis", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Pancreatitis", {"Gastro-Intestinal Disorders (non-Infective)"});
        add(map, "Pain requiring palliative age", {"Pain Requiring Palliative Care"});
        add(map, "DVT", {"Deep Vein Thrombosis (DVT)"});

        // Oral diseases
        add(map, "Tooth decay", {"Dental Caries"});
        add(map, "Periodontitis", {"Gingivitis"});
        add(map, "Gum disease", {"Gingivitis"});
        add(map, "Oral Candidiasis", {"Other Oral Conditions"});
        add(map, "Oral Thrush", {"Other Oral Conditions"});
        add(map, "Stomatitis", {"Other Oral Conditions"});
        add(map, "Dental Abscess", {"Other Oral Conditions"});
        add(map, "Tooth Abscess", {"Other Oral Conditions"});
        add(map, "Toothache", {"Other Oral Conditions"});
        add(map, "Aphthous Ulcer", {"Other Oral Conditions"});
        add(map, "Glossitis", {"Other Oral Conditions"});
        add(map, "Pulpitis", {"Dental Caries"});

        // ENT conditions
        add(map, "Otitis externa", {"Otitis external"});
        add(map, "Otitis Media", {"Otitis media acute and chronic"});
        add(map, "ASOM", {"Otitis media acute and chronic"});
        add(map, "CSOM", {"Otitis media acute and chronic"});
        add(map, "Deafness", {"Hearing loss"});
        add(map, "Allergic Rhinitis", {"Rhinitis"});
        add(map, "Rhinosinusitis", {"Sinusitis"});
        add(map, "Nosebleed", {"Epistaxis"});
        add(map, "Tonsillopharyngitis", {"Tonsillitis"});
        add(map, "Peritonsillar Abscess", {"Tonsillitis"});
        add(map, "Adenoiditis", {"Adenoid Hypertrophy"});
        add(map, "Impacted Ear Wax", {"Other ENT conditions"});
        add(map, "Cerumen Impaction", {"Other ENT conditions"});
        add(map, "Laryngitis", {"Other ENT conditions"});
        add(map, "Nasal Polyps", {"Other ENT conditions"});

        // Eye conditions
        add(map, "Vernal Conjunctivitis", {"Allergic conjunctivitis"});
        add(map, "Conjunctivitis", {"Bacterial Conjunctivitis"});
        add(map, "Pink Eye", {"Bacterial Conjunctivitis"});
        add(map, "Cataract", {"Operable Cataract (< 6/60)"});
        add(map, "Myopia", {"Refractive errors"});
        add(map, "Hyperopia", {"Refractive errors"});
        add(map, "Hypermetropia", {"Refractive errors"});
        add(map, "Astigmatism", {"Refractive errors"});
        add(map, "Presbyopia", {"Refractive errors"});
        add(map, "Xerophthalmia", {"Vitamin A Deficiency"});
        add(map, "Night Blindness", {"Vitamin A Deficiency"});
        add(map, "Other forms of conjuctivitis", {"Other eye conditions"});
        add(map, "Ocular trauma and burns", {"Other eye conditions"});
        add(map, "Uveitis", {"Other eye conditions"});
        add(map, "Endophthalmitis", {"Other eye conditions"});
        add(map, "Ocular Tumors", {"Tumours"});
        add(map, "Strabismus(All types)", {"Other eye conditions"});
        add(map, "Ptosis and other lid disorders", {"Other eye conditions"});
        add(map, "Squamous cell carcinoma of conjuctiva", {"Tumours"});
        add(map, "Retinoblastoma", {"Tumours"});
        add(map, "Other malignant tumors of the eye", {"Tumours"});
        add(map, "Other benign tumors/growth of the eye", {"Tumours"});
        add(map, "Other eye disorders", {"Other eye conditions"});
        add(map, "Spectacles dispensed", {"Other eye conditions"});
        add(map, "Stye", {"Other eye conditions"});
        add(map, "Hordeolum", {"Other eye conditions"});
        add(map, "Chalazion", {"Other eye conditions"});
        add(map, "Blepharitis", {"Other eye conditions"});
        add(map, "Pterygium", {"Other eye conditions"});
        add(map, "Dacryocystitis", {"Other eye conditions"});
        add(map, "Dry Eye Syndrome", {"Other eye conditions"});

        // Mental health & neurological
        add(map, "Anxiety disorders", {"Anxiety - Generalized anxiety Disorder"});
        add(map, "Anxiety", {"Anxiety - Generalized anxiety Disorder"});
        add(map, "Generalized Anxiety Disorder", {"Anxiety - Generalized anxiety Disorder"});
        add(map, "Panic Disorder", {"Anxiety - Panic Disorder"});
        add(map, "Social Anxiety Disorder", {"Anxiety -Social anxiety Disorders"});
        add(map, "Phobic Disorder", {"Anxiety - Phobic Disorders"});
        add(map, "Anxiety disorders due to GBV", {"Other Adult Mental Disorders"});
        add(map, "Unipolar Depressive Disorder", {"Major Depressive Disorder"});
        add(map, "Depression", {"Major Depressive Disorder"});
        add(map, "Depressive Disorder", {"Major Depressive Disorder"});
        add(map, "Bipolar disorder", {"Bipolar Affective Disorder"});
        add(map, "Bipoalar Affective Disorder", {"Bipolar Affective Disorder"});
        add(map, "Post-Traumatic stress disorder", {"Other Adult Mental Disorders"});
        add(map, "PTSD", {"Other Adult Mental Disorders"});
        add(map, "OCD", {"Other Adult Mental Disorders"});
        add(map, "Epilepsy", {"Epilepsy - Known"});
        add(map, "Seizure Disorder", {"Epilepsy - Known"});
        add(map, "Convulsions", {"Epilepsy - Known"});
        add(map, "HIV related psychosis", {"Other Adult Mental Disorders"});
        add(map, "Psychosis", {"Other Adult Mental Disorders"});
        add(map, "Alzheimer's disease", {"Dementia"});
        add(map, "HIV related dementia", {"Dementia"});
        add(map, "Alcohol related dementia", {"Dementia"});
        add(map, "Dementia due to stroke(Diabetes Hypertension)", {"Dementia"});
        add(map, "Other forms of dementia", {"Dementia"});
        add(map, "Internet addiction", {"Other Adult Mental Disorders"});
        add(map, "Alcohol use disorder", {"Alcohol Use Disorders"});
        add(map, "Alcoholism", {"Alcohol Use Disorders"});
        add(map, "Alcohol withdrawal", {"Alcohol Use Disorders"});
        add(map, "Substance(drug) use disorder", {"Other Adult Mental Disorders"});
        add(map, "Drug Abuse", {"Other Adult Mental Disorders"});
        add(map, "Delirium", {"Other Adult Mental Disorders"});
        add(map, "Intellectual disability", {"Learning Disability"});
        add(map, "Autism spectrum disorders", {"Other Childhood Mental Disorders"});
        add(map, "Autism", {"Other Childhood Mental Disorders"});
        add(map, "Aphasia due to stroke", {"Other Adult Mental Disorders"});
        add(map, "Dysarthria due to stroke", {"Other Adult Mental Disorders"});
        add(map, "Speech disorders due to head injury", {"Other Adult Mental Disorders"});
        add(map, "Down's syndrome", {"Down Syndrome (DS)"});
        add(map, "Trisomy 21", {"Down Syndrome (DS)"});
        add(map, "Cerebral Palsy(CP)", {"CP/PM/LD"});
        add(map, "Cerebral palsy or delayed milestones", {"CP/PM/LD"});
        add(map, "Cerebral Palsy", {"CP/PM/LD"});
        add(map, "CP", {"CP/PM/LD"});
        add(map, "CP/PMLD", {"CP/PM/LD"});
        add(map, "Delayed milestones", {"CP/PM/LD"});
        add(map, "Child abuse and neglect", {"Other Childhood Mental Disorders"});
        add(map, "Attention deficit hyperactivity disorder(ADHD)",
            {"Other Childhood Mental Disorders"});
        add(map, "ADHD", {"Other Childhood Mental Disorders"});
        add(map, "Conduct disorder", {"Other Childhood Mental Disorders"});
        add(map, "Eating disorders(Bulimia anorexia nervosa etc)",
            {"Eating disorders (anorexia, Bulimia, other feeding)"});
        add(map, "Anorexia Nervosa", {"Eating disorders (anorexia, Bulimia, other feeding)"});
        add(map, "Bulimia Nervosa", {"Eating disorders (anorexia, Bulimia, other feeding)"});
        add(map, "Somatoform disorders", {"Other Adult Mental Disorders"});
        add(map, "Sleeping disorders", {"Other Adult Mental Disorders"});
        add(map, "Insomnia", {"Other Adult Mental Disorders"});
        add(map, "Enuresis/Encopresis", {"Other Childhood Mental Disorders"});
        add(map, "Enuresis", {"Other Childhood Mental Disorders"});
        add(map, "Encopresis", {"Other Childhood Mental Disorders"});
        add(map, "Mental illness due to other medical or surgical condition",
            {"Other Adult Mental Disorders"});
        add(map, "Attempted suicide or self-harm", {"Other Adult Mental Disorders"});
        add(map, "Coma", {"Persons in Coma / Emergency Care"});
        add(map, "Migraine", {"Others"});
        add(map, "Bell's Palsy", {"Others"});
        add(map, "Peripheral Neuropathy", {"Others"});
        add(map, "Guillain Barre Syndrome", {"Others"});

        // Chronic respiratory diseases
        add(map, "Asthma", {"Asthma - Known"});
        add(map, "Bronchial Asthma", {"Asthma - Known"});
        add(map, "Status Asthmaticus", {"Asthma - Known"});
        add(map, "Chronic obstructive pulmonary disease(COPD)",
            {"Chronic Obstructive Pulmonary Disease (COPD) - Known"});
        add(map, "COPD", {"Chronic Obstructive Pulmonary Disease (COPD) - Known"});
        add(map, "Emphysema", {"Chronic Obstructive Pulmonary Disease (COPD) - Known"});
        add(map, "Chronic Bronchitis", {"Chronic Obstructive Pulmonary Disease (COPD) - Known"});
        add(map, "Chronic respiratory diseases", {"Other Chronic Respiratory diseases"});
        add(map, "Bronchiectasis", {"Other Chronic Respiratory diseases"});
        add(map, "Pulmonary Fibrosis", {"Other Chronic Respiratory diseases"});

        // Cancers
        add(map, "CA Cervix", {"Cervical Cancer"});
        add(map, "CA Prostate", {"Prostate Cancer"});
        add(map, "CA Breast", {"Breast Cancer"});
        add(map, "CA Lung", {"Lung Cancer"});
        add(map, "Hepatocellular Carcinoma", {"Liver Cancer"});
        add(map, "Colorectal Cancer", {"Colon Cancer"});
        add(map, "Kaposi's Sarcoma", {"Kaposis Sarcoma"});
        add(map, "KS", {"Kaposis Sarcoma"});

        // Disabilities
        add(map, "Individuals with mental impairment", {"Individuals with Mentally impairment"});
        add(map, "Individuals with emotional impairment",
            {"Individuals with Emotionally impairment"});
        add(map, "Albinism", {"Individuals with Albinism"});
        add(map, "Dwarfism", {"Individuals with Dwarfism"});

        // Cardiovascular diseases
        add(map, "Stroke/CVA", {"Stroke/ CardiovascularAccident(CVA)"});
        add(map, "Stroke", {"Stroke/ CardiovascularAccident(CVA)"});
        add(map, "CVA", {"Stroke/ CardiovascularAccident(CVA)"});
        add(map, "Cerebrovascular Accident", {"Stroke/ CardiovascularAccident(CVA)"});
        add(map, "TIA", {"Stroke/ CardiovascularAccident(CVA)"});
        add(map, "Hypertension", {"Hypertension - Known"});
        add(map, "HTN", {"Hypertension - Known"});
        add(map, "HBP", {"Hypertension - Known"});
        add(map, "High Blood Pressure", {"Hypertension - Known"});
        add(map, "Hypertensive Emergency", {"Hypertension - Known"});
        add(map, "Hypertensive Urgency", {"Hypertension - Known"});
        add(map, "Hypertensive Crisis", {"Hypertension - Known"});
        add(map, "Congestive Heart Failure", {"Heart failure"});
        add(map, "Congestive Cardiac Failure", {"Heart failure"});
        add(map, "CCF", {"Heart failure"});
        add(map, "CHF", {"Heart failure"});
        add(map, "Myocardial Infarction", {"Ischemic Heart Diseases"});
        add(map, "Angina Pectoris", {"Ischemic Heart Diseases"});
        add(map, "Coronary Artery Disease", {"Ischemic Heart Diseases"});
        add(map, "IHD", {"Ischemic Heart Diseases"});
        add(map, "RHD", {"Rheumatic Heart Diseases"});
        add(map, "Rheumatic Fever", {"Rheumatic Heart Diseases"});
        add(map, "Chronic Heart Diseases", {"Other Cardiovascular Diseases"});
        add(map, "Atrial Fibrillation", {"Other Cardiovascular Diseases"});
        add(map, "Cardiomyopathy", {"Other Cardiovascular Diseases"});
        add(map, "Pericarditis", {"Other Cardiovascular Diseases"});
        add(map, "Endocarditis", {"Other Cardiovascular Diseases"});
        add(map, "Myocarditis", {"Other Cardiovascular Diseases"});

        // Renal diseases
        add(map, "AKI", {"Acute Kidney injury"});
        add(map, "Acute Renal Failure", {"Acute Kidney injury"});
        add(map, "AGN", {"Acute glomerulonephritis"});
        add(map, "Glomerulonephritis", {"Acute glomerulonephritis"});
        add(map, "Nephrotic", {"Nephrotic syndrome"});

        // Liver diseases
        add(map, "Cirrhosis", {"Liver Cirrhosis"});
        add(map, "HBV", {"Hepatitis B"});
        add(map, "HCV", {"Hepatitis C"});
        add(map, "Hepatic Abscess", {"Liver Abscess"});

        // Endocrine & metabolic
        add(map, "Diabetes mellitus", {"Diabetes mellitus - Known - Other Forms"});
        add(map, "Diabetes", {"Diabetes mellitus - Known - Other Forms"});
        add(map, "DM", {"Diabetes mellitus - Known - Other Forms"});
        add(map, "T1DM", {"Diabetes mellitus - Known - Type 1"});
        add(map, "T2DM", {"Diabetes mellitus - Known - Type 2"});
        add(map, "IDDM", {"Diabetes mellitus - Known - Type 1"});
        add(map, "NIDDM", {"Diabetes mellitus - Known - Type 2"});
        add(map, "DKA", {"Diabetes mellitus - Known - Other Forms"});
        add(map, "Hyperglycemia", {"Diabetes mellitus - Known - Other Forms"});
        add(map, "Goiter", {"Thyroid Disease"});
        add(map, "Hyperthyroidism", {"Thyroid Disease"});
        add(map, "Hypothyroidism", {"Thyroid Disease"});
        add(map, "Graves Disease", {"Thyroid Disease"});
        add(map, "Hypoglycemia", {"Other Endocrine and Metabolic Diseases"});
        add(map, "Dyslipidemia", {"Other Endocrine and Metabolic Diseases"});
        add(map, "Cushing Syndrome", {"Other Endocrine and Metabolic Diseases"});
        add(map, "Addison Disease", {"Other Endocrine and Metabolic Diseases"});

        // Injuries, bites, RTIs, minor operations
        add(map, "Road traffic injuries - Motor bicycles", {"Road Traffic Injuries - Motor Cycle"});
        add(map, "Road traffic injuries - Motorcycle", {"Road Traffic Injuries - Motor Cycle"});
        add(map, "Road traffic injuries - Motor vehicle", {"Road Traffic Injuries - Motor Vehicle"});
        add(map, "Road traffic injuries - Other", {"Road Traffic Injuries - Others"});
        add(map, "RTA", {"Road Traffic Injuries - Others"});
        add(map, "Injuries due to GBV", {"injuries due to Gender based violence"});
        add(map, "GBV", {"injuries due to Gender based violence"});
        add(map, "Sexual Assault", {"injuries due to Gender based violence"});
        add(map, "Domestic Violence", {"injuries due to Gender based violence"});
        add(map, "Injuries/trauma - Other causes",
            {"Injuries (Trauma due to other causes)"});
        add(map, "Trauma", {"Injuries (Trauma due to other causes)"});
        add(map, "Fracture", {"Injuries (Trauma due to other causes)"});
        add(map, "Burns", {"Injuries (Trauma due to other causes)"});
        add(map, "Scald", {"Injuries (Trauma due to other causes)"});
        add(map, "Laceration", {"Injuries (Trauma due to other causes)"});
        add(map, "Sprain", {"Injuries (Trauma due to other causes)"});
        add(map, "Dislocation", {"Injuries (Trauma due to other causes)"});
        add(map, "Head Injury", {"Injuries (Trauma due to other causes)"});
        add(map, "Snakebite", {"Snake bites"});
        add(map, "Bee sting", {"Insect bites"});
        add(map, "Wasp sting", {"Insect bites"});
        add(map, "Scorpion sting", {"Insect bites"});
        add(map, "Other minor operations in OPD", {"Other Minor Operations"});
        add(map, "Circumcision", {"Other Minor Operations"});
        add(map, "Incision and Drainage", {"Other Minor Operations"});
        add(map, "Suturing", {"Other Minor Operations"});
        add(map, "Wound Debridement", {"Other Minor Operations"});

        // NTDs
        add(map, "Kala azar", {"Leishmaniasis"});
        add(map, "Hydrocele", {"Lymphatic Filariasis (hydrocele)"});
        add(map, "Lymphatic filariasis(Lymphoedema)",
            {"Lymphatic Filariasis (Lympoedema)"});
        add(map, "Elephantiasis", {"Lymphatic Filariasis (Lympoedema)"});
        add(map, "Bilharzia", {"Urinary Schistosomiasis"});
        add(map, "River Blindness", {"Onchocerciasis"});

        // Maternal conditions & cancer screening
        add(map, "Abortions due to GBV", {"Abortions due to Gender-Based Violence (GBV)"});
        add(map, "Incomplete Abortion", {"Abortions due to other causes"});
        add(map, "Complete Abortion", {"Abortions due to other causes"});
        add(map, "Threatened Abortion", {"Abortions due to other causes"});
        add(map, "Missed Abortion", {"Abortions due to other causes"});
        add(map, "Septic Abortion", {"Abortions due to other causes"});
        add(map, "Spontaneous Abortion", {"Abortions due to other causes"});
        add(map, "Inevitable Abortion", {"Abortions due to other causes"});
        add(map, "Miscarriage", {"Abortions due to other causes"});
        add(map, "Abortion", {"Abortions due to other causes"});
        add(map, "MIP", {"Malaria in pregnancy"});
        add(map, "Preeclampsia", {"High blood pressure in pregnancy"});
        add(map, "Pre-eclampsia", {"High blood pressure in pregnancy"});
        add(map, "Eclampsia", {"High blood pressure in pregnancy"});
        add(map, "Pregnancy Induced Hypertension", {"High blood pressure in pregnancy"});
        add(map, "PIH", {"High blood pressure in pregnancy"});
        add(map, "Gestational Hypertension", {"High blood pressure in pregnancy"});
        add(map, "Gestational Diabetes", {"Diabetes in Pregnancy"});
        add(map, "GDM", {"Diabetes in Pregnancy"});
        add(map, "Prolonged Labour", {"Obstructed labour"});
        add(map, "Postpartum Sepsis", {"Puerperal sepsis"});
        add(map, "Postpartum Psychosis", {"Psychosis of Postpartum onset"});
        add(map, "APH", {"Haemorrhage related to pregnancy (APH)"});
        add(map, "Antepartum Haemorrhage", {"Haemorrhage related to pregnancy (APH)"});
        add(map, "Placenta Praevia", {"Haemorrhage related to pregnancy (APH)"});
        add(map, "Placenta Previa", {"Haemorrhage related to pregnancy (APH)"});
        add(map, "Abruptio Placentae", {"Haemorrhage related to pregnancy (APH)"});
        add(map, "PPH", {"Haemorrhage related to pregnancy (PPH)"});
        add(map, "Postpartum Haemorrhage", {"Haemorrhage related to pregnancy (PPH)"});
        add(map, "Retained Placenta", {"Haemorrhage related to pregnancy (PPH)"});
        add(map, "Breast cancer screening", {"Breast cancer - Total Screened"});
        add(map, "Breast cancer screened and positive",
            {"Breast cancer - No. with breast cancer"});
        add(map, "Cervical cancer screened", {"Cervical cancer - Total Screened"});
        add(map, "Cervical cancer screening", {"Cervical cancer - Total Screened"});
        add(map, "Cervical cancer screened and positive",
            {"Cervical cancer - No. with cervical cancer"});

        // TB & Nutrition
        add(map, "Pulmonary Tuberculosis (PTB)", {"OPD - No. of presumptive diagnosed with TB"});
        add(map, "Pulmonary TB", {"OPD - No. of presumptive diagnosed with TB"});
        add(map, "PTB", {"OPD - No. of presumptive diagnosed with TB"});
        add(map, "Extra-Pulmonary TB", {"OPD - No. of presumptive diagnosed with TB"});
        add(map, "EPTB", {"OPD - No. of presumptive diagnosed with TB"});
        add(map, "Presumptive TB", {"OPD - No. of presumptive TB cases identified"});
        add(map, "TB Screening", {"OPD - No. screened for TB"});
        add(map, "MAM", {"Identified malnourished - MAM"});
        add(map, "Moderate Acute Malnutrition", {"Identified malnourished - MAM"});
        add(map, "Severe Acute Malnutrition(SAM)",
            {"Identified malnourished - SAM - Without Oedema"});
        add(map, "Severe Acute Malnutrition",
            {"Identified malnourished - SAM - Without Oedema"});
        add(map, "SAM", {"Identified malnourished - SAM - Without Oedema"});
        add(map, "Kwashiorkor", {"Identified malnourished - SAM - With Oedema"});
        add(map, "Marasmus", {"Identified malnourished - SAM - Without Oedema"});
        add(map, "Underweight", {"Identified malnourished - Underweight"});
        add(map, "Overweight", {"Identified malnourished - Overweight / Obese"});
        add(map, "Obesity", {"Identified malnourished - Overweight / Obese"});
        add(map, "Obese", {"Identified malnourished - Overweight / Obese"});

        // Deaths
        add(map, "BID", {"Deaths in OPD"});
        add(map, "DOA", {"Deaths in OPD"});
        add(map, "Brought in dead", {"Deaths in OPD"});
        add(map, "Dead on arrival", {"Deaths in OPD"});

        return map;
    }();
    return aliases.value(compactDiagnosis, {});
}

QStringList heuristicHmisRows(const QString& diagnosis) {
    const DiagnosisText text(diagnosis);

    // 1. Deaths in OPD
    if (!text.hasAnyPhrase({"fetal death", "intrauterine fetal death", "stillbirth", "still birth",
                            "stillborn", "macerated stillbirth", "fresh stillbirth"}) &&
        !text.hasAnyWord({"iufd", "msb", "fsb"}) &&
        (text.hasAnyPrefix({"death", "mortality", "died", "expired"}) ||
         text.hasAnyPhrase({"deaths in opd", "brought in dead", "dead on arrival",
                            "passed away", "opd bid", "bid opd"}) ||
         text.containsWord("doa") || text.normalized() == "bid")) {
        return {QStringLiteral("Deaths in OPD")};
    }

    // 2. Cancer screening & cancers (before generic organ rules)
    if (text.hasAnyPhrase({"breast cancer screening", "screened for breast cancer",
                           "breast cancer screened", "breast screening"})) {
        if (text.hasAnyPrefix({"positive", "confirm", "diagnos"})) {
            return {QStringLiteral("Breast cancer - No. with breast cancer")};
        }
        return {QStringLiteral("Breast cancer - Total Screened")};
    }
    if (text.hasAnyPhrase({"cervical cancer screening", "screened for cervical cancer",
                           "cervical cancer screened", "cervical screening", "pap smear",
                           "cervical smear", "via screening", "via test", "via negative",
                           "via positive", "hpv screening", "visual inspection with acetic acid",
                           "ca cervix screening", "ca cx screening"})) {
        if (text.hasAnyPrefix({"positive", "confirm", "diagnos"}) &&
            !text.containsPhrase("negative")) {
            return {QStringLiteral("Cervical cancer - No. with cervical cancer")};
        }
        return {QStringLiteral("Cervical cancer - Total Screened")};
    }
    if (text.hasAnyPhrase({"cervical cancer", "ca cervix", "ca cx", "carcinoma of cervix",
                           "cervical carcinoma"})) {
        return {QStringLiteral("Cervical Cancer")};
    }
    if (text.hasAnyPhrase({"prostate cancer", "ca prostate", "prostatic carcinoma",
                           "carcinoma of prostate"})) {
        return {QStringLiteral("Prostate Cancer")};
    }
    if (text.hasAnyPhrase({"breast cancer", "ca breast", "carcinoma of breast",
                           "breast carcinoma"})) {
        return {QStringLiteral("Breast Cancer")};
    }
    if (text.hasAnyPhrase({"lung cancer", "ca lung", "bronchogenic carcinoma",
                           "pulmonary carcinoma"})) {
        return {QStringLiteral("Lung Cancer")};
    }
    if (text.hasAnyPhrase({"liver cancer", "ca liver", "hepatocellular carcinoma", "hepatoma",
                           "hepatic carcinoma"})) {
        return {QStringLiteral("Liver Cancer")};
    }
    if (text.hasAnyPhrase({"colon cancer", "colorectal cancer", "rectal cancer", "ca colon",
                           "bowel cancer"})) {
        return {QStringLiteral("Colon Cancer")};
    }
    if (text.hasAnyPhrase({"kaposi sarcoma", "kaposis sarcoma", "kaposi s sarcoma"}) ||
        text.containsWord("kaposi")) {
        return {QStringLiteral("Kaposis Sarcoma")};
    }
    if (text.hasAnyPhrase({"oral cancer", "mouth cancer", "tongue cancer", "lip cancer",
                           "oral carcinoma"})) {
        return {QStringLiteral("Oral Cancers")};
    }
    if (text.hasAnyPhrase({"head and neck cancer", "laryngeal cancer", "nasopharyngeal cancer",
                           "thyroid cancer", "pharyngeal cancer"})) {
        return {QStringLiteral("Head and neck cancers")};
    }
    if (text.hasAnyPrefix({"cancer", "carcinoma", "lymphoma", "leukemia", "sarcoma", "myeloma",
                           "malignancy", "melanoma", "glioblastoma", "osteosarcoma",
                           "retinoblastoma"})) {
        return {QStringLiteral("Other Cancers")};
    }

    // 3. TB & Leprosy
    if (text.hasAnyPhrase({"rifampicin resistant tb", "mdr tb", "rr tb", "xdr tb",
                           "presumptive mdr tb", "drug resistant tb", "rifampicin resistant"})) {
        return {QStringLiteral("Rifampicin resistant TB cases")};
    }
    if (text.hasAnyPhrase({"presumptive tb", "suspected tb", "tb suspect"})) {
        if (text.containsWord("art")) {
            return {QStringLiteral("ART - No. of presumptive TB cases identified")};
        }
        if (text.hasAnyPhrase({"outreach", "out reach", "out reaches"})) {
            return {QStringLiteral("Out Reaches - No. of presumptive TB cases identified")};
        }
        return {QStringLiteral("OPD - No. of presumptive TB cases identified")};
    }
    if (text.hasAnyPhrase({"screened for tb", "tb screening", "tb screen"})) {
        if (text.containsWord("art")) {
            return {QStringLiteral("ART - No. screened for TB")};
        }
        if (text.hasAnyPhrase({"outreach", "out reach", "out reaches"})) {
            return {QStringLiteral("Out Reaches - No. screened for TB")};
        }
        return {QStringLiteral("OPD - No. screened for TB")};
    }
    if (text.hasAnyPrefix({"tubercul"}) ||
        text.hasAnyWord({"ptb", "eptb", "tb", "mtb", "tbm"}) ||
        text.hasAnyPhrase({"pulmonary tb", "extra pulmonary tb", "extrapulmonary tb",
                           "potts disease", "pott disease", "tb lymphadenitis",
                           "disseminated tb", "miliary tb"})) {
        if (text.containsWord("art")) {
            return {QStringLiteral("ART - No. of presumptive diagnosed with TB")};
        }
        if (text.hasAnyPhrase({"outreach", "out reach", "out reaches"})) {
            return {QStringLiteral("Out Reaches - No. of presumptive diagnosed with TB")};
        }
        return {QStringLiteral("OPD - No. of presumptive diagnosed with TB")};
    }
    if (text.hasAnyPrefix({"leprosy", "hansen"})) {
        if (text.containsWordPrefix("screen")) {
            return {QStringLiteral("New and relapse leprosy cases registered - Screened")};
        }
        if (text.containsWordPrefix("presum") || text.containsWordPrefix("suspect")) {
            return {QStringLiteral("New and relapse leprosy cases registered - Presumed")};
        }
        return {QStringLiteral("New and relapse leprosy cases registered - Diagnosed")};
    }

    // 4. Maternal / obstetric / postpartum conditions (before generic malaria/HTN/DM/sepsis/mental)
    if (text.hasAnyPhrase({"malaria in pregnancy", "pregnant with malaria", "pregnancy malaria"}) ||
        text.containsWord("mip")) {
        return {QStringLiteral("Malaria in pregnancy")};
    }
    if (text.hasAnyPrefix({"preeclampsia", "eclampsia"}) ||
        text.hasAnyPhrase({"pre eclampsia", "high blood pressure in pregnancy",
                           "hypertension in pregnancy", "gestational hypertension",
                           "pregnancy induced hypertension", "hellp syndrome"}) ||
        text.containsWord("pih")) {
        return {QStringLiteral("High blood pressure in pregnancy")};
    }
    if (text.hasAnyPhrase({"diabetes in pregnancy", "gestational diabetes",
                           "diabetic pregnancy"}) ||
        text.containsWord("gdm")) {
        return {QStringLiteral("Diabetes in Pregnancy")};
    }
    if (text.hasAnyPhrase({"obstructed labor", "prolonged labor", "cephalopelvic disproportion",
                           "arrested labor", "shoulder dystocia"}) ||
        text.containsWord("cpd")) {
        return {QStringLiteral("Obstructed labour")};
    }
    if (text.hasAnyPhrase({"puerperal sepsis", "postpartum sepsis", "postpartum endometritis",
                           "puerperal infection"})) {
        return {QStringLiteral("Puerperal sepsis")};
    }
    if (text.hasAnyPhrase({"postpartum psychosis", "puerperal psychosis",
                           "psychosis of postpartum onset"})) {
        return {QStringLiteral("Psychosis of Postpartum onset")};
    }
    if (text.hasAnyPhrase({"postpartum ptsd", "post traumatic stress disorder of postpartum onset",
                           "postpartum post traumatic"})) {
        return {QStringLiteral("Post Traumatic Stress Disorder of Postpartum onset")};
    }
    if (text.hasAnyPhrase({"antepartum hemorrhage", "hemorrhage related to pregnancy aph",
                           "placenta previa", "placenta praevia", "abruptio placentae",
                           "placental abruption"}) ||
        text.containsWord("aph")) {
        return {QStringLiteral("Haemorrhage related to pregnancy (APH)")};
    }
    if (text.hasAnyPhrase({"postpartum hemorrhage", "hemorrhage related to pregnancy pph",
                           "retained placenta"}) ||
        text.containsWord("pph")) {
        return {QStringLiteral("Haemorrhage related to pregnancy (PPH)")};
    }
    if (text.hasAnyPrefix({"abortion", "miscarriage"})) {
        if (text.hasAnyWord({"gbv", "sgbv", "rape", "assault"}) ||
            text.hasAnyPhrase({"gender based violence", "sexual violence", "sexual assault"})) {
            return {QStringLiteral("Abortions due to Gender-Based Violence (GBV)")};
        }
        return {QStringLiteral("Abortions due to other causes")};
    }

    // 5. Neonatal conditions (before generic sepsis/pneumonia/meningitis/tetanus/conjunctivitis)
    if (text.hasAnyPhrase({"neonatal tetanus", "tetanus neonatorum"})) {
        return {QStringLiteral("Neonatal tetanus")};
    }
    if (text.hasAnyPhrase({"ophthalmia neonatorum", "neonatal conjunctivitis"})) {
        return {QStringLiteral("Ophthalmia neonatorum")};
    }
    if (text.hasAnyPhrase({"neonatal sepsis", "early neonatal sepsis", "late neonatal sepsis"})) {
        if (text.hasAnyPhrase({"8 28", "late neonatal", "8 to 28"})) {
            return {QStringLiteral("Neonatal Sepsis (8-28days)")};
        }
        return {QStringLiteral("Neonatal Sepsis (0-7days)")};
    }
    if (text.hasAnyPhrase({"neonatal pneumonia", "early neonatal pneumonia",
                           "late neonatal pneumonia"})) {
        if (text.hasAnyPhrase({"8 28", "late neonatal", "8 to 28"})) {
            return {QStringLiteral("Neonatal Pneumonia(8-28days)")};
        }
        return {QStringLiteral("Neonatal Pneumonia (0-7days)")};
    }
    if (text.hasAnyPhrase({"neonatal meningitis"})) {
        return {QStringLiteral("Neonatal Meningitis")};
    }
    if (text.hasAnyPhrase({"neonatal jaundice", "newborn jaundice", "kernicterus",
                           "neonatal hyperbilirubinemia"})) {
        return {QStringLiteral("Neonatal Jaundice")};
    }
    if (text.hasAnyPrefix({"prematur", "preterm", "omphalitis"}) ||
        text.hasAnyPhrase({"birth asphyxia", "low birth weight", "cord sepsis",
                           "umbilical sepsis", "neonatal hypoglycemia",
                           "respiratory distress syndrome of newborn", "meconium aspiration",
                           "transient tachypnea", "neonatal condition", "neonatal conditions",
                           "neonatal fever", "premature baby"}) ||
        text.containsWord("lbw") || text.containsWord("vlbw")) {
        return {QStringLiteral("Other Neonatal Conditions")};
    }

    // 6. Epidemic-prone & notifiable diseases
    if (text.hasAnyPhrase({"adverse event following immunization",
                           "adverse events following immunization", "vaccine reaction"}) ||
        text.containsWord("aefi")) {
        if (text.containsWord("serious") || text.containsWord("severe")) {
            return {QStringLiteral("Adverse Events Following Immunization (AEFI) - Serious")};
        }
        return {QStringLiteral("Adverse Events Following Immunization (AEFI) - Non Serious")};
    }
    if (text.hasAnyPhrase({"acute flaccid paralysis", "poliomyelitis"}) ||
        text.hasAnyWord({"afp", "polio"})) {
        return {QStringLiteral("Acute Flaccid Paralysis")};
    }
    if (text.hasAnyPrefix({"cholera"}) || text.containsPhrase("vibrio cholerae")) {
        return {QStringLiteral("Cholera")};
    }
    if (text.hasAnyPrefix({"dysentery", "shigell"}) ||
        text.hasAnyPhrase({"bloody diarrhea", "diarrhea with blood", "bloody stools",
                           "amebic dysentery", "bacillary dysentery", "intestinal amebiasis"})) {
        return {QStringLiteral("Dysentery")};
    }
    if (text.hasAnyPhrase({"guinea worm", "dracunculiasis"}) ||
        text.containsWord("dracunculus")) {
        return {QStringLiteral("Guinea Worm")};
    }
    if (text.hasAnyPrefix({"measles", "rubeola", "morbilli"})) {
        return {QStringLiteral("Measles")};
    }
    if (text.hasAnyPrefix({"plague"}) || text.containsPhrase("yersinia pestis")) {
        return {QStringLiteral("Plague")};
    }
    if (text.containsPhrase("yellow fever")) {
        return {QStringLiteral("Yellow Fever")};
    }
    if (text.hasAnyPrefix({"ebola", "marburg", "lassa", "dengue"}) ||
        text.hasAnyPhrase({"viral hemorrhagic fever", "viral hemorrhagic fevers",
                           "rift valley fever", "crimean congo"})) {
        return {QStringLiteral("Other Viral Haemorrhagic Fevers")};
    }
    if (text.hasAnyPrefix({"covid", "coronavirus"}) || text.containsPhrase("sars cov")) {
        return {QStringLiteral("Covid-19")};
    }
    if (text.hasAnyPhrase({"influenza like illness", "emerging infectious disease",
                           "emerging infectious diseases", "severe acute respiratory syndrome"}) ||
        text.hasAnyWord({"ili", "sars"})) {
        return {QStringLiteral(
            "Other Emerging infectious Diseases e.g. Influenza like Illness (ILI), SARS")};
    }
    if (text.hasAnyPhrase({"severe acute respiratory infection",
                           "severe acute respiratory infections"}) ||
        text.containsWord("sari")) {
        return {QStringLiteral("Severe Acute Respiratory Infection (SARI)")};
    }
    if (text.hasAnyPrefix({"typhoid", "paratyphoid"}) ||
        text.hasAnyPhrase({"enteric fever", "salmonella typhi", "widal positive",
                           "positive widal", "widal reactive"})) {
        return {QStringLiteral("Typhoid Fever")};
    }
    if (text.hasAnyPrefix({"brucell"})) {
        return {QStringLiteral("Brucellosis")};
    }
    if (text.hasAnyPrefix({"trypanosom"}) || text.containsPhrase("sleeping sickness")) {
        return {QStringLiteral("Sleeping sickness")};
    }
    if (text.hasAnyPrefix({"tetanus"})) {
        return {QStringLiteral("Tetanus (over 28 days)")};
    }

    // 7. Neglected Tropical Diseases (NTDs)
    if (text.hasAnyPrefix({"leishmani"}) || text.containsPhrase("kala azar")) {
        return {QStringLiteral("Leishmaniasis")};
    }
    if (text.hasAnyPrefix({"filarias", "elephantias", "hydrocele", "lymphedema"}) ||
        text.containsPhrase("lymphatic filariasis")) {
        if (text.hasAnyPrefix({"hydrocele"})) {
            return {QStringLiteral("Lymphatic Filariasis (hydrocele)")};
        }
        return {QStringLiteral("Lymphatic Filariasis (Lympoedema)")};
    }
    if (text.hasAnyPrefix({"schistosom", "bilharzi"})) {
        if (text.hasAnyPhrase({"intestinal schistosomiasis", "s mansoni", "schistosoma mansoni"})) {
            return {QStringLiteral("Intestinal Schistosomiasis")};
        }
        return {QStringLiteral("Urinary Schistosomiasis")};
    }
    if (text.hasAnyPrefix({"onchocerc"}) || text.containsPhrase("river blindness")) {
        return {QStringLiteral("Onchocerciasis")};
    }

    // 8. Foreign body in ENT/airway (before generic foreign body removal / injuries)
    if (text.hasAnyPhrase({"foreign body in nose", "foreign body in ear",
                           "foreign body in throat", "foreign body nose", "foreign body ear",
                           "foreign body throat", "foreign body nostril", "foreign body bronchus",
                           "foreign body esophagus", "foreign body airway",
                           "aero digestive system", "fb ear", "fb nose", "fb throat"})) {
        return {QStringLiteral("Foreign Body in nose ear and aero- digestive system")};
    }

    // 9. Injuries, bites, RTIs, GBV & minor operations
    if (text.hasAnyPhrase({"road traffic injury", "road traffic injuries", "road traffic accident",
                           "road traffic crash", "motor vehicle accident", "car accident",
                           "motorcycle accident", "motor cycle accident", "motorbike accident",
                           "boda boda", "hit and run"}) ||
        text.hasAnyWord({"rta", "rti", "rtc"})) {
        if (text.hasAnyPhrase({"motor cycle", "motorcycle", "motorbike", "boda boda"}) ||
            text.containsWord("boda")) {
            return {QStringLiteral("Road Traffic Injuries - Motor Cycle")};
        }
        if (text.hasAnyPhrase({"motor vehicle", "car accident", "bus accident", "truck accident",
                               "taxi accident", "van accident"})) {
            return {QStringLiteral("Road Traffic Injuries - Motor Vehicle")};
        }
        if (text.hasAnyWord({"bicycle", "cyclist"})) {
            return {QStringLiteral("Road Traffic Injuries - Bicycle")};
        }
        if (text.containsWord("pedestrian")) {
            return {QStringLiteral("Road Traffic Injuries - Pedestrian")};
        }
        return {QStringLiteral("Road Traffic Injuries - Others")};
    }
    if (text.hasAnyPhrase({"snake bite", "snake bites", "snakebite", "viper bite", "cobra bite",
                           "venomous bite"})) {
        return {QStringLiteral("Snake bites")};
    }
    if (text.hasAnyPhrase({"insect bite", "insect bites", "bee sting", "wasp sting",
                           "hornet sting", "scorpion sting", "spider bite", "ant bite",
                           "tick bite"})) {
        return {QStringLiteral("Insect bites")};
    }
    if (text.hasAnyPhrase({"suspected rabies", "animal bite suspected rabies", "rabies exposure",
                           "dog bite", "rabid animal"}) ||
        text.containsWord("rabies")) {
        return {QStringLiteral("Animal Bites (suspected rabies)")};
    }
    if (text.hasAnyPhrase({"animal bite", "animal bites", "cat bite", "monkey bite", "rat bite",
                           "human bite", "cow bite", "goat bite", "wild animal bite",
                           "domestic animal bite"})) {
        if (text.hasAnyWord({"wild", "monkey", "hyena", "jackal", "bat", "fox", "snake"})) {
            return {QStringLiteral("Animal bites - Wild")};
        }
        return {QStringLiteral("Animal bites - Domestic")};
    }
    if (text.hasAnyPhrase({"jaw injury", "jaw injuries", "jaw fracture", "mandible fracture",
                           "mandibular fracture", "maxillary fracture", "maxillofacial injury",
                           "maxillofacial trauma", "tmj dislocation"})) {
        return {QStringLiteral("Jaw injuries")};
    }
    if (text.hasAnyPhrase({"tooth extraction", "tooth extractions", "dental extraction",
                           "extraction of tooth"})) {
        return {QStringLiteral("Tooth extractions")};
    }
    if (text.hasAnyPhrase({"dental filling", "dental fillings", "tooth filling",
                           "tooth restoration"})) {
        return {QStringLiteral("Dental Fillings")};
    }
    if (text.hasAnyPrefix({"circumcis", "sutur", "debridement"}) ||
        text.hasAnyPhrase({"incision and drainage", "minor operation", "minor operations",
                           "minor surgery", "minor procedure", "nail avulsion",
                           "foreign body removal"})) {
        return {QStringLiteral("Other Minor Operations")};
    }
    const bool hasGbv =
        text.hasAnyWord({"gbv", "sgbv", "rape", "defilement"}) ||
        text.hasAnyPhrase({"gender based violence", "sexual violence", "sexual assault",
                           "domestic violence", "intimate partner violence"});
    if (hasGbv) {
        if (text.hasAnyWord({"sti", "stis", "std", "stds"}) ||
            text.hasAnyPhrase({"sexually transmitted", "post exposure prophylaxis"})) {
            return {QStringLiteral(
                "Sexually Transmitted Infection due to Sexual Gender Based Violence")};
        }
        return {QStringLiteral("injuries due to Gender based violence")};
    }
    if (text.hasAnyPrefix({"fractur", "dislocat", "sprain", "lacerat", "contus", "concussi",
                           "amputat", "trauma", "scald", "assault"}) ||
        text.hasAnyWord({"burn", "burns", "bruise", "bruises", "fall", "fell", "gunshot",
                         "injury", "injuries", "crush", "hematoma"}) ||
        text.hasAnyPhrase({"thermal burn", "chemical burn", "electric shock", "head injury",
                           "cut wound", "stab wound", "gunshot wound", "blunt trauma",
                           "penetrating injury", "soft tissue injury", "crush injury",
                           "whiplash injury", "muscle strain", "ankle sprain"})) {
        return {QStringLiteral("Injuries (Trauma due to other causes)")};
    }

    // 10. Surgical Site Infections
    if (text.hasAnyPhrase({"surgical site infection", "surgical site infections",
                           "post op infection", "post operative infection",
                           "postoperative wound infection", "wound dehiscence"}) ||
        text.containsWord("ssi")) {
        return {QStringLiteral("Surgical Site Infections(SSI)")};
    }

    // 11. Malaria (non-pregnancy)
    if (!text.hasAnyPhrase({"no malaria", "malaria negative", "negative for malaria",
                            "not malaria", "no mps"}) &&
        !text.containsWord("negative") &&
        (text.hasAnyPrefix({"malaria"}) || text.hasAnyWord({"mrdt", "mps"}) ||
         text.hasAnyPhrase({"malaria rdt", "bs for mps", "b s for mps", "bs for malaria",
                            "b s for malaria", "plasmodium falciparum", "blackwater fever"}))) {
        if (text.hasAnyPhrase({"malaria test", "malaria tested", "tested for malaria"})) {
            return {QStringLiteral("Malaria Tested (B/S & RDT)")};
        }
        if (text.hasAnyWord({"confirmed", "positive", "pos", "pf"}) ||
            text.hasAnyPrefix({"plasmodium"})) {
            return {QStringLiteral("Malaria confirmed (B/S & RDT)")};
        }
        if (text.containsWord("treated")) {
            return {QStringLiteral("Total malaria cases treated")};
        }
        return {QStringLiteral("Suspected Malaria (fever)")};
    }

    // 12. Meningitis (non-neonatal)
    if (text.hasAnyPrefix({"meningit", "meningococc", "meningoencephalit"})) {
        if (text.hasAnyPhrase({"hematological meningitis"})) {
            return {QStringLiteral("Haematological Meningitis")};
        }
        if (text.hasAnyPhrase({"bacterial meningitis", "pyogenic meningitis",
                               "pneumococcal meningitis", "meningococcal meningitis",
                               "hib meningitis", "purulent meningitis"})) {
            return {QStringLiteral("Bacterial Meningitis")};
        }
        return {QStringLiteral("Other types of meningitis")};
    }

    // 13. STIs & Genitourinary infections (before generic candidiasis/skin/herpes)
    if (text.hasAnyPhrase({"pelvic inflammatory disease", "acute pid", "chronic pid",
                           "salpingitis", "tubo ovarian abscess"}) ||
        text.containsWord("pid")) {
        return {QStringLiteral("Pelvic Inflammatory Disease (PID)")};
    }
    if (text.hasAnyPrefix({"gonorrhea", "gonococcal", "urethrit"}) ||
        text.hasAnyPhrase({"urethral discharge", "urethral discharges",
                           "urethral discharge syndrome", "non specific urethritis",
                           "non gonococcal urethritis", "nongonococcal urethritis"}) ||
        text.hasAnyWord({"ngu", "uds"})) {
        return {QStringLiteral("Urethral discharges")};
    }
    const bool herpesNotGenital = text.hasAnyPhrase(
        {"herpes zoster", "herpes ophthalmicus", "herpes labialis", "oral herpes"});
    if (text.hasAnyPrefix({"syphilis", "chancroid"}) ||
        (!herpesNotGenital &&
         (text.hasAnyPhrase({"genital herpes", "herpes simplex", "hsv 2", "hsv2"}) ||
          text.hasAnyWord({"syphilis", "chancroid"}))) ||
        text.hasAnyPhrase({"genital ulcer", "genital ulcers", "genital ulcer disease"}) ||
        text.containsWord("gud")) {
        return {QStringLiteral("Genital ulcers")};
    }
    if (text.hasAnyPrefix({"chlamyd", "trichomon", "cervicit", "vaginit", "vaginosis",
                           "condylom", "donovanosis"}) ||
        text.hasAnyPhrase({"vaginal discharge", "vaginal discharge syndrome",
                           "vaginal candidiasis", "vulvovaginal candidiasis",
                           "vulvo vaginal candidosis", "candidal vaginitis", "genital wart",
                           "genital warts", "anogenital wart", "anogenital warts",
                           "inguinal bubo", "granuloma inguinale", "epididymo orchitis",
                           "pubic lice", "pediculosis pubis", "sexually transmitted infection",
                           "sexually transmitted disease"}) ||
        text.hasAnyWord({"sti", "stis", "std", "stds", "vds", "lgv"})) {
        return {QStringLiteral("Other Sexually Transmitted Infections")};
    }
    if (text.containsPhrase("complicated uti")) {
        return {QStringLiteral("Complicated UTI")};
    }
    if (text.containsPhrase("uncomplicated uti")) {
        return {QStringLiteral("Uncomplicated UTI")};
    }
    if (!text.hasAnyPhrase({"genital urinary infection", "genitourinary infection"}) &&
        (text.hasAnyWord({"uti", "utis"}) ||
         text.hasAnyPrefix({"cystitis", "pyelonephritis", "urosepsis"}) ||
         text.hasAnyPhrase({"urinary tract infection", "urinary tract infections",
                            "urinary infection", "urinary tract sepsis"}))) {
        return {QStringLiteral("Urinary Tract Infections (UTI)")};
    }

    // 14. Renal diseases
    if (text.hasAnyPhrase({"acute kidney injury", "acute renal failure", "acute renal injury"}) ||
        text.hasAnyWord({"aki", "arf"})) {
        return {QStringLiteral("Acute Kidney injury")};
    }
    if (text.hasAnyPrefix({"glomerulonephrit"}) || text.containsWord("agn")) {
        return {QStringLiteral("Acute glomerulonephritis")};
    }
    if (text.hasAnyPrefix({"nephrotic"})) {
        return {QStringLiteral("Nephrotic syndrome")};
    }

    // 15. Liver diseases
    if (text.hasAnyPhrase({"hepatitis a", "hep a", "hav"})) {
        return {QStringLiteral("Hepatitis A")};
    }
    if (text.hasAnyPhrase({"hepatitis b", "hep b"}) || text.containsWord("hbv")) {
        return {QStringLiteral("Hepatitis B")};
    }
    if (text.hasAnyPhrase({"hepatitis c", "hep c"}) || text.containsWord("hcv")) {
        return {QStringLiteral("Hepatitis C")};
    }
    if (text.hasAnyPhrase({"hepatitis d", "hep d"}) || text.containsWord("hdv")) {
        return {QStringLiteral("Hepatitis D")};
    }
    if (text.hasAnyPhrase({"hepatitis e", "hep e"}) || text.containsWord("hev")) {
        return {QStringLiteral("Hepatitis E")};
    }
    if (text.hasAnyPrefix({"cirrhosis"}) ||
        text.hasAnyPhrase({"liver cirrhosis", "hepatic cirrhosis"})) {
        return {QStringLiteral("Liver Cirrhosis")};
    }
    if (text.hasAnyPhrase({"liver abscess", "hepatic abscess", "amebic liver abscess",
                           "pyogenic liver abscess"})) {
        return {QStringLiteral("Liver Abscess")};
    }

    // 16. ENT conditions (before generic Cough/Cold)
    if (text.hasAnyPhrase({"mastoid abscess"})) {
        return {QStringLiteral("Mastoid abscess")};
    }
    if (text.hasAnyPrefix({"mastoidit"})) {
        return {QStringLiteral("Mastoiditis")};
    }
    if (text.hasAnyPhrase({"otitis externa", "otitis external", "swimmers ear",
                           "swimmer s ear"})) {
        return {QStringLiteral("Otitis external")};
    }
    if (text.hasAnyPhrase({"otitis media", "ear infection", "ear discharge",
                           "acute suppurative otitis media",
                           "chronic suppurative otitis media"}) ||
        text.hasAnyWord({"asom", "csom", "aom"})) {
        return {QStringLiteral("Otitis media acute and chronic")};
    }
    if (text.hasAnyPhrase({"pre auricular", "preauricular"})) {
        return {QStringLiteral("Infected pre -auricular sinuses and abscess")};
    }
    if (text.hasAnyPhrase({"hearing loss", "hearing impairment"}) ||
        text.hasAnyPrefix({"deafness", "presbycusis"})) {
        return {QStringLiteral("Hearing loss")};
    }
    if (text.hasAnyPhrase({"adenoid hypertrophy", "enlarged adenoids"}) ||
        text.hasAnyPrefix({"adenoidit"})) {
        return {QStringLiteral("Adenoid Hypertrophy")};
    }
    if (text.hasAnyPhrase({"tonsillar hypertrophy", "enlarged tonsils"})) {
        return {QStringLiteral("Tonsillar hypertrophy")};
    }
    if (text.hasAnyPrefix({"tonsillit", "tonsillopharyngit", "pharyngotonsillit"}) ||
        text.hasAnyPhrase({"peritonsillar abscess", "quinsy"})) {
        return {QStringLiteral("Tonsillitis")};
    }
    if (text.hasAnyPrefix({"rhinitis"})) {
        return {QStringLiteral("Rhinitis")};
    }
    if (text.hasAnyPrefix({"sinusitis", "rhinosinusitis"})) {
        return {QStringLiteral("Sinusitis")};
    }
    if (text.hasAnyPrefix({"epistaxis"}) ||
        text.hasAnyPhrase({"nose bleed", "nosebleed", "nasal bleeding"})) {
        return {QStringLiteral("Epistaxis")};
    }
    if (text.hasAnyPrefix({"vertigo", "labyrinthit", "meniere"}) ||
        text.containsWord("bppv")) {
        return {QStringLiteral("Vertigo")};
    }
    if (text.hasAnyPrefix({"tinnitus"}) || text.containsPhrase("ringing in ear")) {
        return {QStringLiteral("Tinnitus")};
    }
    if (text.hasAnyPrefix({"laryngit", "cerumen"}) ||
        text.hasAnyPhrase({"ear wax", "impacted wax", "nasal polyp", "nasal polyps",
                           "deviated nasal septum", "deviated septum", "vocal cord",
                           "hoarseness", "ent condition"})) {
        return {QStringLiteral("Other ENT conditions")};
    }

    // 17. Oral & dental diseases
    if (text.hasAnyPhrase({"dental caries", "tooth decay", "dental cavity"}) ||
        text.hasAnyPrefix({"pulpitis"})) {
        return {QStringLiteral("Dental Caries")};
    }
    if (text.hasAnyPrefix({"gingivitis", "periodontit"}) ||
        text.hasAnyPhrase({"bleeding gums", "gum disease", "periodontal disease"})) {
        return {QStringLiteral("Gingivitis")};
    }
    if (text.hasAnyPhrase({"hiv oral", "oral hairy leukoplakia"})) {
        return {QStringLiteral("HIV-Oral lesions")};
    }
    if (text.hasAnyPrefix({"stomatitis", "glossitis", "toothache", "halitosis"}) ||
        text.hasAnyPhrase({"oral candidiasis", "oral thrush", "oral herpes", "herpes labialis",
                           "aphthous ulcer", "mouth ulcer", "dental abscess", "tooth abscess",
                           "periapical abscess", "angular cheilitis", "oral condition"})) {
        return {QStringLiteral("Other Oral Conditions")};
    }

    // 18. Eye conditions
    if (text.hasAnyPhrase({"allergic conjunctivitis", "vernal conjunctivitis",
                           "vernal keratoconjunctivitis"})) {
        return {QStringLiteral("Allergic conjunctivitis")};
    }
    if (text.hasAnyPhrase({"bacterial conjunctivitis", "purulent conjunctivitis", "pink eye"}) ||
        text.hasAnyPrefix({"conjunctivit"})) {
        return {QStringLiteral("Bacterial Conjunctivitis")};
    }
    if (text.hasAnyPrefix({"keratitis"}) ||
        text.hasAnyPhrase({"corneal ulcer", "corneal ulcers", "herpes ophthalmicus"})) {
        return {QStringLiteral("Corneal Ulcers/ Keratitis")};
    }
    if (text.hasAnyPrefix({"cataract"})) {
        if (text.hasAnyPhrase({"un operable", "inoperable"})) {
            return {QStringLiteral("Un Operable Cataract (>6/60)")};
        }
        return {QStringLiteral("Operable Cataract (< 6/60)")};
    }
    if (text.hasAnyPrefix({"myopia", "hyperopia", "hypermetropia", "astigmatism",
                           "presbyopia"}) ||
        text.hasAnyPhrase({"refractive error", "refractive errors"})) {
        return {QStringLiteral("Refractive errors")};
    }
    if (text.hasAnyPrefix({"glaucoma"})) {
        return {QStringLiteral("Glaucoma")};
    }
    if (text.hasAnyPrefix({"trachoma"})) {
        return {QStringLiteral("Trachoma")};
    }
    if (text.hasAnyPhrase({"vitamin a deficiency", "night blindness", "bitot spots",
                           "bitots spots"}) ||
        text.hasAnyPrefix({"xerophthalmia"})) {
        return {QStringLiteral("Vitamin A Deficiency")};
    }
    if (text.hasAnyPhrase({"diabetic retinopathy"})) {
        return {QStringLiteral("Diabetic Retinopathy (All stages)")};
    }
    if (text.hasAnyPhrase({"chorioretinal", "macular degeneration", "retinal detachment",
                           "vitreous hemorrhage", "macular edema"}) ||
        text.hasAnyPrefix({"retinopath"})) {
        return {QStringLiteral("Chorioretinal, Macular & Vitreous Disorders")};
    }
    if (text.hasAnyPhrase({"corneal scar", "corneal scars"})) {
        return {QStringLiteral("Corneal scars (Non trachomatous)")};
    }
    if (text.hasAnyPrefix({"blindness"})) {
        return {QStringLiteral("Blindness")};
    }
    if (text.hasAnyPrefix({"hordeolum", "chalazion", "blepharitis", "uveitis", "iritis",
                           "pterygium", "dacryocystitis", "scleritis", "episcleritis",
                           "strabismus", "endophthalmitis", "ptosis"}) ||
        text.hasAnyPhrase({"dry eye", "squint", "eye infection", "ocular trauma",
                           "eye condition"})) {
        return {QStringLiteral("Other eye conditions")};
    }

    // 19. Respiratory conditions (COPD checked before acute bronchitis/pneumonia!)
    if (text.hasAnyPrefix({"copd", "emphysema"}) ||
        text.hasAnyPhrase({"chronic obstructive pulmonary disease",
                           "chronic obstructive airway disease", "chronic bronchitis"})) {
        if (text.hasAnyPhrase({"new", "newly diagnosed"})) {
            return {QStringLiteral("Chronic Obstructive Pulmonary Disease (COPD) - New")};
        }
        return {QStringLiteral("Chronic Obstructive Pulmonary Disease (COPD) - Known")};
    }
    if (text.hasAnyPrefix({"asthma", "wheez", "bronchospasm"}) ||
        text.hasAnyPhrase({"reactive airway disease", "status asthmaticus"})) {
        if (text.hasAnyPhrase({"new", "newly diagnosed"})) {
            return {QStringLiteral("Asthma - New")};
        }
        return {QStringLiteral("Asthma - Known")};
    }
    if (text.hasAnyPrefix({"bronchiectas"}) ||
        text.hasAnyPhrase({"pulmonary fibrosis", "interstitial lung disease",
                           "chronic respiratory disease", "chronic respiratory diseases",
                           "pleural effusion", "pneumothorax"})) {
        return {QStringLiteral("Other Chronic Respiratory diseases")};
    }
    if (!text.hasAnyPhrase({"no pneumonia", "no pneumonias", "not pneumonia",
                            "negative for pneumonia"})) {
        if (text.hasAnyPhrase({"severe pneumonia", "severe bronchopneumonia", "severe lrti"})) {
            return {QStringLiteral("Severe Pneumonia")};
        }
        if (text.hasAnyPrefix({"pneumonia", "bronchopneumonia", "pneumonitis", "bronchiolit",
                               "bronchit", "pneumocystis", "empyema"}) ||
            text.hasAnyWord({"lrti", "lrtis", "pcp"}) ||
            text.hasAnyPhrase({"lower respiratory tract infection", "lower respiratory infection",
                               "chest infection", "acute chest infection"})) {
            return {QStringLiteral("Pneumonia")};
        }
    }
    const bool coldMatch = text.containsWordPrefix("cold") &&
                           !text.hasAnyPhrase({"cold abscess", "cold sore", "cold sores"});
    if (coldMatch ||
        text.hasAnyPrefix({"cough", "influenza", "pharyngitis", "coryza", "tracheitis",
                           "croup", "epiglottitis"}) ||
        text.hasAnyPhrase({"common cold", "sore throat", "flu like illness",
                           "upper respiratory infection", "upper respiratory tract infection",
                           "acute respiratory infection", "acute respiratory tract infection",
                           "allergic cough", "whooping cough", "nasal congestion"}) ||
        text.hasAnyWord({"urti", "urtis", "flu", "ari"})) {
        return {QStringLiteral("Cough or cold - No pneumonia")};
    }

    // 20. Gastrointestinal & intestinal worms
    if (text.hasAnyPrefix({"diarrhea", "gastroenteritis", "rotavir", "giardi", "enterocolitis",
                           "norovir", "campylobacter", "cryptosporid"}) ||
        text.hasAnyPhrase({"loose stools", "watery stools", "loose motions", "running stomach",
                           "acute gastroenteritis", "acute ge"})) {
        if (text.hasAnyWord({"persistent", "chronic"})) {
            return {QStringLiteral("Diarrhoea - Persistent")};
        }
        return {QStringLiteral("Diarrhoea - Acute")};
    }
    if (text.hasAnyPrefix({"helminth", "ascari", "hookworm", "tapeworm", "taeni", "pinworm",
                           "enterobi", "trichur", "strongyloid", "roundworm", "whipworm"}) ||
        text.hasAnyPhrase({"intestinal worm", "intestinal worms", "worm infestation"})) {
        return {QStringLiteral("Intestinal Worms")};
    }
    if (text.hasAnyPrefix({"gastrit", "dyspepsi", "constipat", "hemorrhoid", "appendicit",
                           "cholecystit", "cholelithias", "pancreatit", "diverticulit",
                           "esophagit", "colit"}) ||
        text.hasAnyWord({"pud", "gerd", "ibs", "piles", "heartburn", "hernia"}) ||
        text.hasAnyPhrase({"peptic ulcer", "gastric ulcer", "duodenal ulcer", "acid reflux",
                           "gastroesophageal reflux", "irritable bowel", "intestinal obstruction",
                           "anal fissure", "abdominal pain", "epigastric pain",
                           "gastro intestinal disorder", "gastrointestinal disorder",
                           "non infective"})) {
        return {QStringLiteral("Gastro-Intestinal Disorders (non-Infective)")};
    }

    // 21. Cardiovascular & cerebrovascular diseases
    if (text.hasAnyPrefix({"stroke", "cerebrovascular"}) ||
        text.hasAnyPhrase({"cardiovascular accident", "cerebrovascular accident",
                           "transient ischemic attack", "ischemic stroke",
                           "hemorrhagic stroke"}) ||
        text.hasAnyWord({"cva", "tia"})) {
        return {QStringLiteral("Stroke/ CardiovascularAccident(CVA)")};
    }
    if (!text.hasAnyPhrase({"pulmonary hypertension", "portal hypertension",
                            "ocular hypertension", "intracranial hypertension"}) &&
        (text.hasAnyPrefix({"hypertens"}) || text.hasAnyWord({"htn", "hbp"}) ||
         text.hasAnyPhrase({"high blood pressure", "high bp", "elevated bp",
                            "elevated blood pressure", "raised bp", "raised blood pressure"}))) {
        if (text.hasAnyPhrase({"new", "newly diagnosed"})) {
            return {QStringLiteral("Hypertension - New")};
        }
        return {QStringLiteral("Hypertension - Known")};
    }
    if (text.hasAnyPhrase({"heart failure", "cardiac failure", "congestive heart failure",
                           "congestive cardiac failure", "left ventricular failure",
                           "right ventricular failure", "biventricular failure"}) ||
        text.hasAnyWord({"ccf", "chf", "lvf", "rvf", "bvf"})) {
        return {QStringLiteral("Heart failure")};
    }
    if (text.hasAnyPrefix({"angina", "ischemic"}) ||
        text.hasAnyPhrase({"ischemic heart disease", "myocardial infarction",
                           "coronary artery disease", "acute coronary syndrome"}) ||
        text.hasAnyWord({"ihd", "acs", "stemi", "nstemi", "mi"})) {
        return {QStringLiteral("Ischemic Heart Diseases")};
    }
    if (text.hasAnyPhrase({"rheumatic heart disease", "rheumatic fever"}) ||
        text.containsWord("rhd")) {
        return {QStringLiteral("Rheumatic Heart Diseases")};
    }
    if (text.hasAnyPhrase({"congenital heart disease", "ventricular septal defect",
                           "atrial septal defect", "patent ductus arteriosus",
                           "tetralogy of fallot"}) ||
        text.hasAnyWord({"vsd", "asd", "pda"})) {
        return {QStringLiteral("Congenital Heart Diseases")};
    }
    if (text.hasAnyPhrase({"deep vein thrombosis", "deep venous thrombosis"}) ||
        text.containsWord("dvt")) {
        return {QStringLiteral("Deep Vein Thrombosis (DVT)")};
    }
    if (text.hasAnyPrefix({"cardiomyopath", "pericardit", "endocardit", "myocardit",
                           "arrhythmi"}) ||
        text.hasAnyPhrase({"atrial fibrillation", "heart block", "valvular heart disease",
                           "cor pulmonale", "pericardial effusion", "mitral stenosis",
                           "mitral regurgitation", "aortic stenosis", "aortic regurgitation",
                           "cardiovascular disease"}) ||
        text.hasAnyWord({"afib", "svt", "dcm", "ppcm", "hhd"})) {
        return {QStringLiteral("Other Cardiovascular Diseases")};
    }

    // 22. Haematological & sickle cell
    if (text.hasAnyPrefix({"sickle"}) || text.hasAnyWord({"sickler", "scd"})) {
        if (text.hasAnyPhrase({"new", "newly diagnosed"})) {
            return {QStringLiteral("Sickle Cell Anaemia - New")};
        }
        return {QStringLiteral("Sickle Cell Anaemia - Known")};
    }
    if (text.hasAnyPrefix({"hemophilia"})) {
        return {QStringLiteral("Haemophilia")};
    }
    if (text.hasAnyPrefix({"anemia", "anemic", "hemoglobinopath", "thalassemia"}) ||
        text.hasAnyPhrase({"low hemoglobin", "low hb", "hb low", "severe pallor"})) {
        return {QStringLiteral("Other Haemoglobinopathies")};
    }

    // 23. Endocrine & metabolic disorders
    if (!text.containsPhrase("diabetes insipidus") &&
        (text.hasAnyPrefix({"diabet", "hyperglyc"}) ||
         text.hasAnyWord({"dm", "t1dm", "t2dm", "iddm", "niddm", "dm1", "dm2", "dka", "hhs"}))) {
        const bool isNew = text.hasAnyPhrase({"new", "newly diagnosed"});
        const bool isType1 = text.hasAnyPhrase({"type 1", "type i", "dm1"}) ||
                             text.hasAnyWord({"t1dm", "iddm"});
        const bool isType2 = text.hasAnyPhrase({"type 2", "type ii", "dm2"}) ||
                             text.hasAnyWord({"t2dm", "niddm"});
        if (isNew) {
            if (isType1) return {QStringLiteral("Diabetes mellitus - New - Type 1")};
            if (isType2) return {QStringLiteral("Diabetes mellitus - New - Type 2")};
            return {QStringLiteral("Diabetes mellitus - New - Other Forms")};
        }
        if (isType1) return {QStringLiteral("Diabetes mellitus - Known - Type 1")};
        if (isType2) return {QStringLiteral("Diabetes mellitus - Known - Type 2")};
        return {QStringLiteral("Diabetes mellitus - Known - Other Forms")};
    }
    if (text.hasAnyPrefix({"thyroid", "goiter", "hyperthyroid", "hypothyroid", "thyroidit",
                           "thyrotoxicos"}) ||
        text.hasAnyPhrase({"graves disease", "hashimoto"})) {
        return {QStringLiteral("Thyroid Disease")};
    }
    if (text.hasAnyPrefix({"hypoglyc", "dyslipid", "hypercholesterol", "hyperlipid",
                           "hyperuricem", "cushing", "addison", "hypocalcem", "hypokalem",
                           "hyponatrem", "hyperkalem"}) ||
        text.hasAnyPhrase({"diabetes insipidus", "metabolic syndrome", "electrolyte imbalance",
                           "endocrine disorder", "metabolic disorder"})) {
        return {QStringLiteral("Other Endocrine and Metabolic Diseases")};
    }

    // 24. Mental health & neurological disorders
    if (text.hasAnyPhrase({"brief psychotic"})) {
        return {QStringLiteral("Brief Psychotic Disorder")};
    }
    if (text.hasAnyPrefix({"schizophreni"})) {
        return {QStringLiteral("Schizophrenia")};
    }
    if (text.hasAnyPrefix({"bipolar"})) {
        return {QStringLiteral("Bipolar Affective Disorder")};
    }
    if (text.hasAnyPrefix({"depress"}) ||
        text.hasAnyPhrase({"major depressive", "unipolar depressive"})) {
        return {QStringLiteral("Major Depressive Disorder")};
    }
    if (text.hasAnyPrefix({"phobi"})) {
        return {QStringLiteral("Anxiety - Phobic Disorders")};
    }
    if (text.hasAnyPhrase({"social anxiety"})) {
        return {QStringLiteral("Anxiety -Social anxiety Disorders")};
    }
    if (text.hasAnyPhrase({"panic disorder", "panic attack"})) {
        return {QStringLiteral("Anxiety - Panic Disorder")};
    }
    if (text.hasAnyPrefix({"anxiety"}) || text.containsWord("gad")) {
        return {QStringLiteral("Anxiety - Generalized anxiety Disorder")};
    }
    if (text.hasAnyPrefix({"alcohol"}) ||
        text.hasAnyPhrase({"alcohol use disorder", "alcohol dependence", "alcohol withdrawal"})) {
        return {QStringLiteral("Alcohol Use Disorders")};
    }
    if (text.hasAnyPrefix({"epilep", "seizure", "convulsion"}) ||
        text.hasAnyPhrase({"grand mal", "petit mal", "tonic clonic", "status epilepticus"}) ||
        text.containsWord("fits")) {
        if (text.hasAnyPhrase({"new", "newly diagnosed"})) {
            return {QStringLiteral("Epilepsy - New")};
        }
        return {QStringLiteral("Epilepsy - Known")};
    }
    if (text.hasAnyPrefix({"autism", "enuresis", "encopresis"}) ||
        text.containsWord("adhd") ||
        text.hasAnyPhrase({"conduct disorder", "childhood mental disorder",
                           "attention deficit"})) {
        return {QStringLiteral("Other Childhood Mental Disorders")};
    }
    if (text.hasAnyPrefix({"parkinson"})) {
        return {QStringLiteral("Parkinson's disease")};
    }
    if (text.hasAnyPrefix({"dementia", "alzheimer"})) {
        return {QStringLiteral("Dementia")};
    }
    if (text.hasAnyWord({"coma", "unconscious"})) {
        return {QStringLiteral("Persons in Coma / Emergency Care")};
    }
    if (text.hasAnyPhrase({"down syndrome", "downs syndrome", "down s syndrome", "trisomy 21"})) {
        return {QStringLiteral("Down Syndrome (DS)")};
    }
    if (text.hasAnyPhrase({"cerebral palsy", "delayed milestones", "developmental delay",
                           "spastic diplegia", "spastic quadriplegia", "spastic hemiplegia"}) ||
        text.hasAnyWord({"cp", "gdd"})) {
        return {QStringLiteral("CP/PM/LD")};
    }
    if (text.hasAnyPhrase({"learning disability", "intellectual disability",
                           "mental retardation"})) {
        return {QStringLiteral("Learning Disability")};
    }
    if (text.hasAnyPrefix({"anorexi", "bulimi"}) || text.containsPhrase("eating disorder")) {
        return {QStringLiteral("Eating disorders (anorexia, Bulimia, other feeding)")};
    }
    if (text.hasAnyWord({"ptsd", "ocd", "insomnia", "suicide", "delirium"}) ||
        text.hasAnyPrefix({"psychosis", "psychotic", "somatoform"}) ||
        text.hasAnyPhrase({"substance use", "drug abuse", "self harm", "sleeping disorder",
                           "adult mental disorder"})) {
        return {QStringLiteral("Other Adult Mental Disorders")};
    }
    if (text.hasAnyPrefix({"migraine", "neuropath", "neuralgi"}) ||
        text.hasAnyPhrase({"bells palsy", "bell s palsy", "guillain barre",
                           "facial palsy", "trigeminal neuralgia"})) {
        return {QStringLiteral("Others")};
    }

    // 25. Disabilities
    if (text.containsPhrase("difficulty in seeing") || text.containsPhrase("visual impairment")) {
        return {QStringLiteral("Individuals with Difficulty in seeing")};
    }
    if (text.hasAnyPrefix({"albinism"})) {
        return {QStringLiteral("Individuals with Albinism")};
    }
    if (text.containsPhrase("difficulty in hearing")) {
        return {QStringLiteral("Individuals with Difficulty in hearing")};
    }
    if (text.hasAnyPhrase({"speech difficulties", "speech difficulty", "speech impairment"})) {
        return {QStringLiteral("Individuals with Speech Difficulties")};
    }
    if (text.containsPhrase("delayed age specific motor")) {
        return {QStringLiteral("Individuals with delayed age specific motor development")};
    }
    if (text.hasAnyPrefix({"dwarfism", "achondroplasia"})) {
        return {QStringLiteral("Individuals with Dwarfism")};
    }
    if (text.containsPhrase("difficulty understanding")) {
        return {QStringLiteral("Individuals with Difficulty understanding")};
    }
    if (text.containsPhrase("difficulty in remembering")) {
        return {QStringLiteral("Individuals with Difficulty in remembering")};
    }
    if (text.containsPhrase("difficulty in reading")) {
        return {QStringLiteral("Individuals with Difficulty in reading")};
    }
    if (text.containsPhrase("difficulty in writing")) {
        return {QStringLiteral("Individuals with Difficulty in writing")};
    }
    if (text.containsPhrase("difficulty in self care")) {
        return {QStringLiteral("Individuals with Difficulty in self-care")};
    }
    if (text.hasAnyPhrase({"mentally impairment", "mental impairment"})) {
        return {QStringLiteral("Individuals with Mentally impairment")};
    }
    if (text.hasAnyPhrase({"emotionally impairment", "emotional impairment"})) {
        return {QStringLiteral("Individuals with Emotionally impairment")};
    }

    // 26. Nutrition services
    if (text.hasAnyPrefix({"kwashiorkor"}) ||
        text.hasAnyPhrase({"sam with edema", "nutritional edema", "edematous malnutrition"})) {
        return {QStringLiteral("Identified malnourished - SAM - With Oedema")};
    }
    if (text.hasAnyPrefix({"marasm", "malnutrit", "malnourish"}) ||
        text.hasAnyPhrase({"severe acute malnutrition", "sam without edema",
                           "acute malnutrition", "severe wasting", "red muac"}) ||
        text.containsWord("sam")) {
        return {QStringLiteral("Identified malnourished - SAM - Without Oedema")};
    }
    if (text.hasAnyPhrase({"moderate acute malnutrition", "moderate wasting", "yellow muac"}) ||
        text.containsWord("mam")) {
        return {QStringLiteral("Identified malnourished - MAM")};
    }
    if (text.hasAnyWord({"underweight", "stunting", "stunted", "wasting", "wasted"}) ||
        text.hasAnyPhrase({"undernutrition", "undernourished", "failure to thrive"})) {
        return {QStringLiteral("Identified malnourished - Underweight")};
    }
    if (text.hasAnyWord({"overweight", "obese", "obesity"})) {
        return {QStringLiteral("Identified malnourished - Overweight / Obese")};
    }

    // 27. Palliative care pain
    if (text.hasAnyPhrase({"pain requiring palliative", "palliative care pain", "palliative pain"})) {
        return {QStringLiteral("Pain Requiring Palliative Care")};
    }

    // 28. Skin diseases (excluding organ-specific abscesses and oral/vaginal candidiasis)
    const bool skinExcluded =
        text.hasAnyPrefix({"corneal", "mastoid"}) ||
        text.hasAnyPhrase({"oral candidiasis", "vaginal candidiasis", "vulvovaginal candidiasis",
                           "genital wart", "genital warts", "anogenital wart", "anogenital warts",
                           "scarlet fever", "liver abscess", "brain abscess", "lung abscess",
                           "renal abscess", "peritonsillar abscess", "retropharyngeal abscess",
                           "dental abscess", "tooth abscess", "periapical abscess",
                           "pelvic abscess", "tubo ovarian abscess", "appendiceal abscess",
                           "intra abdominal abscess"});
    if (!skinExcluded &&
        (text.hasAnyPrefix({"dermatit", "eczema", "cellulit", "abscess", "tinea", "folliculit",
                            "impetigo", "paronychia", "onychomycos", "wart", "keloid", "wound",
                            "candidiasis", "candidosis", "scabies", "ringworm", "urticaria",
                            "psoriasis", "pyoderma", "furuncul", "carbuncl", "erysipelas",
                            "prurigo", "pruritus", "intertrigo", "pityriasis", "vitiligo",
                            "alopecia", "tungiasis", "jigger", "shingles", "acne",
                            "dermatophytos", "ecthyma", "hidradenit", "pemphigus"}) ||
         text.hasAnyPhrase({"skin disease", "skin diseases", "skin rash", "skin infection",
                            "allergic rash", "diaper rash", "nappy rash", "napkin rash",
                            "bed sore", "bed sores", "bedsore", "pressure sore", "pressure ulcer",
                            "tropical ulcer", "skin ulcer", "leg ulcer", "chronic ulcer",
                            "herpes zoster", "athletes foot", "athlete s foot",
                            "fixed drug eruption", "stevens johnson", "soft tissue infection"}) ||
         text.hasAnyWord({"corporis", "capitis", "pedis", "cruris", "versicolor", "scar", "scars",
                          "boil", "boils", "rash", "rashes"}))) {
        return {QStringLiteral("Skin Diseases")};
    }

    return {};
}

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

        return m_text.hasAnyPrefix({"death", "mortality", "died"}) ||
               m_text.hasAnyPhrase({"deaths in opd", "demise", "brought in dead", "dead on arrival", "dead on admission",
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
                   "puerper",
                   "eclampsia",
                   "preeclampsia",
                   "abortion",
                   "labor",
                   "ectopic",
                   "choriocarcinoma",
               }) ||
               m_text.hasAnyPhrase({"pre eclampsia", "ruptured uterus", "uterine rupture",
                                    "retained placenta", "hellp syndrome",
                                    "amniotic fluid embolism", "placenta previa",
                                    "placenta praevia", "placental abruption",
                                    "abruptio placentae", "hydatidiform mole"}) ||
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
                 "viral pneumonia", "bacterial pneumonia", "interstitial pneumonia",
                 "lower respiratory infection", "lower respiratory tract infection",
                 "lower respiratory tract infections", "chest infection",
                 "acute chest infection"})) {
            return true;
        }

        return m_text.hasAnyPrefix({
                   "pneumonia",
                   "bronchopneumonia",
                   "pleuropneumonia",
                   "pneumonitis",
                   "bronchitis",
                   "bronchiolitis",
                   "pneumocystis",
                   "empyema",
               }) ||
               m_text.containsPhrase("lung abscess") ||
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
                   "epiglottitis",
               }) ||
               m_text.hasAnyPhrase({
                   "upper respiratory infection",
                   "upper respiratory tract infection",
                   "upper respiratory tract infections",
                   "acute respiratory infection",
                   "acute respiratory tract infection",
                   "common cold",
                   "common cold disorder",
                   "allergic cough",
                   "sore throat",
                   "flu like illness",
                   "influenza like illness",
                   "whooping cough",
                   "nasal congestion",
                   "post nasal drip",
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
                                    "shigell", "rotavir", "norovir", "giardi", "enterocolitis",
                                    "campylobacter", "cryptosporid"}) ||
               m_text.hasAnyPhrase({
                   "acute gastroenteritis", "acute diarrhea",
                   "watery diarrhea",       "bloody diarrhea",
                   "persistent diarrhea",   "chronic diarrhea",
                   "chronic watery diarrhea", "travelers diarrhea",
                   "travellers diarrhea",   "salmonella gastroenteritis",
                   "acute diarrheal",       "diarrhea with blood",
                   "loose stools",          "watery stools",
                   "bloody stools",         "running stomach",
                   "loose motions",         "acute ge",
                   "vibrio cholerae",       "amebic dysentery",
                   "bacillary dysentery",   "intestinal amebiasis",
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
        // Stroke / CVA is a neurological diagnosis, not a cardiac condition, even when the
        // register spells it out as "cardiovascular accident".
        if (m_text.hasAnyPrefix({"stroke", "cerebrovascular"}) ||
            m_text.hasAnyPhrase({"cardiovascular accident", "cerebrovascular accident"}) ||
            m_text.containsWord("cva")) {
            return false;
        }
        return m_text.hasAnyPrefix({"cardiac", "heart", "cardiovascular", "myocardial", "angina",
                                    "cardiomyopath", "cardiomegaly", "pericardit", "endocardit",
                                    "myocardit", "arrhythmi"}) ||
               m_text.hasAnyPhrase(
                   {"atrial fibrillation", "rheumatic heart disease", "rheumatic fever",
                    "coronary artery disease", "ischemic heart disease",
                    "hypertensive heart disease", "cor pulmonale", "pericardial effusion",
                    "valvular heart disease", "mitral stenosis", "mitral regurgitation",
                    "aortic stenosis", "aortic regurgitation", "ventricular septal defect",
                    "atrial septal defect", "patent ductus arteriosus", "tetralogy of fallot",
                    "acute coronary syndrome", "heart block", "cardiac arrest",
                    "left ventricular failure", "right ventricular failure",
                    "biventricular failure", "pulmonary edema", "ventricular tachycardia",
                    "congestive cardiac failure", "congestive heart failure", "cardiac failure",
                    "heart failure"}) ||
               m_text.hasAnyWord({"ccf", "chf", "rhd", "ihd", "hhd", "dcm", "ppcm", "afib",
                                  "svt", "stemi", "nstemi", "lvf", "rvf", "bvf"});
    }

    [[nodiscard]] bool hasCervicalCancerTerm() const {
        return m_text.hasAnyPhrase({"cervical cancer", "ca cervix", "ca cx", "carcinoma of cervix",
                                    "carcinoma of the cervix", "cervical carcinoma",
                                    "cancer of cervix", "cancer of the cervix"});
    }

    [[nodiscard]] bool isCervicalScreened() const {
        if (hasCervicalCancerTerm() && m_text.containsWordPrefix("screen")) {
            return true;
        }

        return m_text.hasAnyPhrase(
            {"cervical cancer screened", "cervical cancer screening", "cervical cancer screen",
             "cervical cancer total screened", "screened for cervical cancer", "cervical screening",
             "ca cervix screening", "ca cx screening", "via positive", "via negative",
             "via screening", "via test", "via done", "cervical via",
             "visual inspection with acetic acid", "pap smear", "cervical smear",
             "hpv screening", "colposcopy"});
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
            m_text.hasAnyPhrase({"cervical precancer", "cervical lesion", "via positive",
                                 "cin 1", "cin 2", "cin 3", "high grade squamous"});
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
                                    "b s for malaria", "bs positive", "rdt positive",
                                    "mrdt positive", "mps positive", "plasmodium falciparum",
                                    "p falciparum", "plasmodium vivax", "p vivax", "p ovale",
                                    "p malariae"});
    }

    [[nodiscard]] bool isMalaria() const {
        const bool terms = m_text.hasAnyPrefix({"malaria"}) ||
                           m_text.hasAnyPhrase({"malaria in pregnancy", "malaria confirmed",
                                                "severe malaria", "cerebral malaria",
                                                "complicated malaria", "uncomplicated malaria",
                                                "blackwater fever"}) ||
                           m_text.containsWord("mip") || hasMalariaLabTerms();
        return !isMalariaNegated() && terms;
    }

    [[nodiscard]] bool isMalariaPositive() const {
        return isMalaria() &&
               (m_text.containsWord("confirmed") || m_text.containsWord("positive") ||
                m_text.containsWord("pos") || m_text.hasAnyPrefix({"plasmodium"}) ||
                m_text.hasAnyPhrase({"p falciparum", "p vivax", "p ovale", "p malariae"}) ||
                m_text.containsWord("pf"));
    }

    [[nodiscard]] bool isTbScreened() const {
        return m_text.hasAnyPrefix({"tubercul", "genexpert"}) ||
               m_text.hasAnyWord({"ptb", "eptb", "tb", "mtb", "tbm"}) ||
               m_text.hasAnyPhrase({"tb screening", "screened for tb", "presumptive mdr tb",
                                    "mdr tb", "rr tb", "xdr tb", "rifampicin resistant",
                                    "presumptive tb", "pulmonary tb", "extra pulmonary tb",
                                    "extrapulmonary tb", "tb lymphadenitis", "disseminated tb",
                                    "miliary tb", "sputum afb", "afb positive", "gene xpert",
                                    "xpert mtb", "mantoux", "potts disease", "pott disease",
                                    "kochs disease"});
    }

    [[nodiscard]] bool isSti() const {
        const bool herpesNotSti = m_text.hasAnyPhrase(
            {"herpes zoster", "herpes ophthalmicus", "herpes labialis", "oral herpes"});
        return m_text.hasAnyPrefix({"syphilis", "gonorrhea", "gonococcal", "chlamyd", "trichomon",
                                    "sexually", "chancroid", "condyloma", "urethrit", "cervicit",
                                    "vaginit", "vaginosis", "donovanosis", "ureaplasma"}) ||
               (!herpesNotSti && m_text.hasAnyPrefix({"herpes"})) ||
               m_text.hasAnyWord({"sti", "stis", "std", "stds", "uds", "gud", "vds", "pid", "lgv",
                                  "ngu"}) ||
               m_text.hasAnyPhrase({"genital ulcer",
                                    "genital ulcers",
                                    "genital ulcer disease",
                                    "urethral discharge",
                                    "urethral discharges",
                                    "urethral discharge syndrome",
                                    "non specific urethritis",
                                    "non gonococcal urethritis",
                                    "nongonococcal urethritis",
                                    "vaginal discharge",
                                    "vaginal discharge syndrome",
                                    "vaginal candidiasis",
                                    "vulvo vaginal candidosis",
                                    "vulvovaginal candidiasis",
                                    "candidal vaginitis",
                                    "pelvic inflammatory disease",
                                    "genital wart",
                                    "genital warts",
                                    "anogenital wart",
                                    "anogenital warts",
                                    "genital herpes",
                                    "herpes simplex",
                                    "granuloma inguinale",
                                    "mycoplasma genitalium",
                                    "primary syphilis",
                                    "secondary syphilis",
                                    "latent syphilis",
                                    "congenital syphilis",
                                    "inguinal bubo",
                                    "epididymo orchitis",
                                    "ophthalmia neonatorum",
                                    "bacterial vaginosis",
                                    "pubic lice",
                                    "pediculosis pubis"});
    }

    [[nodiscard]] bool isUrethralDischargeSyndrome() const {
        return m_text.hasAnyPrefix({"gonorrhea", "gonococcal", "urethrit"}) ||
               m_text.hasAnyPhrase({"urethral discharge", "urethral discharges",
                                    "urethral discharge syndrome", "non specific urethritis",
                                    "non gonococcal urethritis", "nongonococcal urethritis",
                                    "infective gonorrhea"}) ||
               m_text.containsWord("ngu") || m_text.containsWord("uds");
    }

    [[nodiscard]] bool isUrinaryTractInfection() const {
        if (m_text.hasAnyPhrase({"genital urinary infection", "genitourinary infection"})) {
            return false;
        }

        return m_text.hasAnyWord({"uti", "utis", "cauti"}) ||
               m_text.hasAnyPrefix({"cystitis", "pyelonephritis", "urosepsis"}) ||
               m_text.hasAnyPhrase({"urinary tract infection", "urinary tract infections",
                                    "urinary infection", "urinary tract sepsis",
                                    "acute cystitis", "complicated uti", "uncomplicated uti",
                                    "recurrent uti", "uti in pregnancy"});
    }

    [[nodiscard]] bool isHypertension() const {
        const bool historyOnly = m_text.containsPhrase("dementia due to stroke");
        const bool excluded =
            historyOnly ||
            m_text.hasAnyPhrase({"pulmonary hypertension", "portal hypertension",
                                 "ocular hypertension", "intracranial hypertension"});
        return !excluded &&
               (m_text.hasAnyPrefix({"hypertens", "preeclampsia", "eclampsia"}) ||
                m_text.hasAnyWord({"htn", "hbp", "pih"}) ||
                m_text.hasAnyPhrase({"high blood pressure", "high bp", "elevated bp",
                                     "elevated blood pressure", "raised bp",
                                     "raised blood pressure", "pre eclampsia",
                                     "hypertensive crisis", "hypertensive emergency",
                                     "hypertensive urgency", "essential hypertension",
                                     "uncontrolled hypertension", "malignant hypertension",
                                     "gestational hypertension",
                                     "pregnancy induced hypertension"}));
    }

    [[nodiscard]] bool isDiabetes() const {
        const bool historyOnly = m_text.containsPhrase("dementia due to stroke");
        const bool excluded = historyOnly || m_text.hasAnyPhrase({"diabetes insipidus"});
        return !excluded &&
               (m_text.hasAnyPrefix({"diabet", "hyperglyc"}) ||
                m_text.hasAnyWord({"dm", "t1dm", "t2dm", "iddm", "niddm", "gdm", "dm1", "dm2",
                                   "dka", "hhs"}) ||
                m_text.hasAnyPhrase({"hyperosmolar hyperglycemic", "impaired glucose"}));
    }

    [[nodiscard]] bool isSkinDisease() const {
        return m_text.hasAnyPrefix({"dermatit",    "eczema",       "cellulit",   
                                    "tinea",       "folliculit",   "impetigo",   "paronychia",
                                    "onychomycos", "wart",         "keloid",     "wound",
                                    "candidiasis", "candidosis",   "scabies",    "ringworm",
                                    "urticaria",   "psoriasis",    "pyoderma",   "furuncul",
                                    "carbuncl",    "erysipelas",   "prurigo",    "pruritus",
                                    "intertrigo",  "pityriasis",   "vitiligo",   "alopecia",
                                    "tungiasis",   "jigger",       "shingles",   "acne",
                                    "dermatophyt", "ecthyma",      "hidradenit", "pemphigus",
                                    "onycholysis"}) ||
               m_text.hasAnyPhrase(
                   {"skin disease",        "skin diseases",  "skin rash",      "skin infection",
                    "allergic rash",       "diaper rash",    "nappy rash",     "napkin rash",
                    "atopic dermatitis",   "contact dermatitis", "seborrheic dermatitis",
                    "lichen planus",       "bullous pemphigoid", "bed sore",   "bed sores",
                    "bedsore",             "pressure sore",  "pressure ulcer", "tropical ulcer",
                    "skin ulcer",          "leg ulcer",      "chronic ulcer",  "venous ulcer",
                    "diabetic foot",       "infected wound", "soft tissue infection",
                    "healing scar",        "healing scars",  "herpes zoster",  "athletes foot",
                    "athlete s foot",      "fixed drug eruption", "stevens johnson", "skin tag"}) ||
               m_text.hasAnyWord({"corporis", "capitis", "pedis", "cruris", "versicolor",
                                  "manuum", "unguium", "scar", "scars", "boil", "boils",
                                  "rash", "rashes"});
    }

    [[nodiscard]] bool isEpilepsy() const {
        return m_text.hasAnyPrefix({"epilep", "seizure", "convulsion", "myoclonic"}) ||
               m_text.hasAnyPhrase({"status epilepticus", "grand mal", "petit mal",
                                    "tonic clonic", "febrile convulsion", "febrile seizure",
                                    "focal seizure", "generalized seizure", "absence seizure"}) ||
               m_text.containsWord("fits");
    }

    [[nodiscard]] bool isCp() const {
        return m_text.hasAnyPhrase({"cerebral palsy", "delayed milestones", "developmental delay",
                                    "global developmental delay", "psychomotor delay",
                                    "spastic diplegia", "spastic quadriplegia",
                                    "spastic hemiplegia"}) ||
               m_text.hasAnyWord({"cp", "gdd"});
    }

    [[nodiscard]] bool isTyphoid() const {
        return m_text.hasAnyPrefix({"typhoid", "paratyphoid", "salmonellos"}) ||
               m_text.hasAnyPhrase({"enteric fever", "salmonella typhi", "s typhi",
                                    "typhoid perforation", "widal positive",
                                    "positive widal", "widal reactive"});
    }

    [[nodiscard]] bool isDysentery() const {
        return m_text.hasAnyPrefix({"dysentery", "shigell"}) ||
               m_text.hasAnyPhrase({"bloody diarrhea", "diarrhea with blood", "bloody stools",
                                    "amebic dysentery", "bacillary dysentery",
                                    "intestinal amebiasis"});
    }

    [[nodiscard]] bool isMeasles() const {
        return m_text.hasAnyPrefix({"measles", "rubeola", "morbilli"});
    }

    [[nodiscard]] bool isMeningitis() const {
        return m_text.hasAnyPrefix({"meningit", "meningococc", "meningoencephalit"}) ||
               m_text.hasAnyPhrase({"bacterial meningitis", "neonatal meningitis",
                                    "pyogenic meningitis", "pneumococcal meningitis",
                                    "hib meningitis", "aseptic meningitis", "fungal meningitis",
                                    "viral meningitis", "tb meningitis",
                                    "cryptococcal meningitis"});
    }

    [[nodiscard]] bool isSepsis() const {
        return m_text.hasAnyPrefix({"sepsis", "septic", "bacteremia", "urosepsis"}) ||
               m_text.hasAnyPhrase({"blood stream infection", "bloodstream infection",
                                    "systemic infection", "septic shock", "neutropenic sepsis",
                                    "neonatal sepsis", "puerperal sepsis", "sirs"});
    }

    [[nodiscard]] bool isAnaemia() const {
        return m_text.hasAnyPrefix({"anemia", "anemic", "hemoglobinopath", "sickle",
                                    "thalassemia"}) ||
               m_text.hasAnyWord({"sickler", "scd"}) ||
               m_text.hasAnyPhrase({"low hemoglobin", "low hb", "hb low", "reduced hemoglobin",
                                    "iron deficiency anemia", "microcytic anemia",
                                    "macrocytic anemia", "megaloblastic anemia",
                                    "pernicious anemia", "hemolytic anemia", "aplastic anemia",
                                    "severe anemia", "moderate anemia", "mild anemia",
                                    "sickle cell disease", "sickle cell crisis",
                                    "sickle cell anemia"});
    }

    [[nodiscard]] bool isAsthmaCopd() const {
        return m_text.hasAnyPrefix({"asthma", "copd", "emphysema", "wheez", "bronchospasm"}) ||
               m_text.hasAnyPhrase({"chronic obstructive pulmonary disease",
                                    "chronic obstructive airway disease",
                                    "chronic airway obstruction", "copd exacerbation",
                                    "chronic respiratory disease", "chronic respiratory diseases",
                                    "reactive airway disease", "status asthmaticus",
                                    "chronic bronchitis"});
    }

    [[nodiscard]] bool isFebrileIllness() const {
        return m_text.hasAnyPrefix({"fever", "febrile", "pyrexia", "hyperpyrexia", "dengue",
                                    "chikungunya", "zika", "ebola", "marburg", "lassa", "brucell",
                                    "trypanosom", "covid", "coronavirus", "rickettsi",
                                    "leptospiros", "listerios", "tonsill", "mastoidit"}) ||
               m_text.containsWord("puo") || isMalaria() || isTyphoid() ||
               isUrinaryTractInfection() || isPneumonia() || isCoughCold() || isMeasles() ||
               isMeningitis() || isSepsis() ||
               m_text.hasAnyPhrase({"yellow fever", "dengue fever", "viral hemorrhagic fever",
                                    "viral hemorrhagic fevers", "rift valley fever",
                                    "rheumatic fever", "scarlet fever", "infectious mononucleosis",
                                    "otitis media", "acute pyelonephritis", "plague",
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
        addIf(isUrethralDischargeSyndrome(), "urethral_discharges");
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

QStringList DiagnosisClassifier::hmisDiagnosisRowsFor(const QString& diagnosis,
                                                      const QStringList& standardLabels) {
    if (diagnosis.trimmed().isEmpty() ||
        diagnosis.trimmed().compare("None", Qt::CaseInsensitive) == 0) {
        return {};
    }

    static QMutex indexMutex;
    static QHash<QString, QHash<QString, QString>> indexCache;
    const QMutexLocker locker(&indexMutex);

    const QString signature = standardLabels.join(QChar(0x1f));
    auto indexIt = indexCache.find(signature);
    if (indexIt == indexCache.end()) {
        QHash<QString, QString> index;
        for (const QString& label : standardLabels) {
            index.insert(compactDiagnosisKey(label), label);
        }
        indexIt = indexCache.insert(signature, index);
    }
    const QHash<QString, QString>& standardIndex = indexIt.value();

    const QString compact = compactDiagnosisKey(diagnosis);
    const auto exact = standardIndex.constFind(compact);
    if (exact != standardIndex.constEnd()) {
        return {exact.value()};
    }

    QStringList matched;
    const auto addResolved = [&](const QStringList& candidates) {
        for (const QString& candidate : candidates) {
            const auto candidateIt = standardIndex.constFind(compactDiagnosisKey(candidate));
            if (candidateIt != standardIndex.constEnd() && !matched.contains(candidateIt.value())) {
                matched << candidateIt.value();
            }
        }
    };

    addResolved(preferredHmisRows(compact));
    if (matched.isEmpty()) {
        addResolved(heuristicHmisRows(diagnosis));
    }
    if (matched.isEmpty()) {
        const auto otherIt = standardIndex.constFind(compactDiagnosisKey("All others"));
        if (otherIt != standardIndex.constEnd()) {
            matched << otherIt.value();
        }
    }
    return matched;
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
