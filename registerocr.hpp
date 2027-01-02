#ifndef REGISTEROCR_HPP
#define REGISTEROCR_HPP

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

struct OcrRowResult {
    QString rawText;
    QString ageCategory;
    QString sex;
    QString newAttendance;
    QStringList diagnoses;
    QString diagnosisText;
    QStringList notes;
    bool needsReview = false;
};

class DiagnosisMapper {
  public:
    explicit DiagnosisMapper(const QStringList& standardDiagnoses);

    [[nodiscard]] QStringList mapToStandard(const QString& rawText,
                                            QStringList* unmapped = nullptr) const;
    [[nodiscard]] QString mapPhrase(const QString& phrase) const;
    [[nodiscard]] const QStringList& standardDiagnoses() const { return m_standard; }

  private:
    struct Entry {
        QString display;
        QString normalized;
    };

    void loadAliases();

    QStringList m_standard;
    QList<Entry> m_entries;
    QList<Entry> m_aliasEntries;
    QHash<QString, QString> m_exactLookup;
};

[[nodiscard]] QString parseAgeToCategory(const QString& raw);
[[nodiscard]] QString parseSexValue(const QString& raw);
[[nodiscard]] QString parseAttendanceValue(const QString& raw);
[[nodiscard]] QStringList splitDiagnosisPhrases(const QString& raw);

#endif  // REGISTEROCR_HPP
