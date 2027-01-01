#ifndef REPORTENGINE_H
#define REPORTENGINE_H

#include <QList>
#include <QString>
#include <QStringList>
#include <array>
#include <cstdint>
#include <optional>

#include "database.hpp"

constexpr int REPORT_AGE_GROUP_COUNT = 6;

enum class ReportAgeGroup : std::uint8_t {
    ZeroTo28Days = 0,
    Days29To4Years,
    FiveYears,
    SixToNineYears,
    TenToNineteenYears,
    TwentyYearsAndAbove,
};

struct AgeSexMatrix {
    // counts[age group][0 = Male, 1 = Female]
    std::array<std::array<int, 2>, REPORT_AGE_GROUP_COUNT> counts{};

    void add(ReportAgeGroup age, const QString& sex);
    [[nodiscard]] int maleTotal() const;
    [[nodiscard]] int femaleTotal() const;
    [[nodiscard]] int total() const;
};

struct ReportAttendance {
    int total = 0;
    AgeSexMatrix bySex;
};

struct SelectedCaseRow {
    QString label;
    int count = 0;
};

struct AilmentRow {
    QString label;
    AgeSexMatrix counts;
};

struct ReferralDestinationRow {
    QString destination;
    AgeSexMatrix counts;
};

struct ReferralReport {
    AgeSexMatrix counts;
    QList<ReferralDestinationRow> byDestination;

    [[nodiscard]] int total() const { return counts.total(); }
    [[nodiscard]] int maleTotal() const { return counts.maleTotal(); }
    [[nodiscard]] int femaleTotal() const { return counts.femaleTotal(); }
};

struct ConsultationReportData {
    int year = 0;
    int month = 0;
    ReportAttendance attendance;
    AgeSexMatrix reattendances;
    QList<SelectedCaseRow> selectedCases;
    QList<AilmentRow> ailments;
    ReferralReport referrals;

    [[nodiscard]] QString periodEndingText() const;
    static QStringList ageGroupLabels();
    static QStringList ageGroupShortLabels();
};

struct PeriodReportData {
    int year = 0;
    int startMonth = 0;
    int endMonth = 0;
    bool annual = false;
    QList<ConsultationReportData> monthly;
    ConsultationReportData aggregate;

    [[nodiscard]] int monthCount() const { return static_cast<int>(monthly.size()); }
    [[nodiscard]] QString periodLabel() const;
    [[nodiscard]] QString reportTitle() const;
};

// Normalizes legacy and new age category labels used in the database.
QString normalizeReportAgeCategory(const QString& category);
// Aggregates the consultation-only 5-year bucket with 6-9 (and legacy 5-9 rows)
// into the standard HMIS 105 "5 - 9 years" age group.
QString hmis105AgeCategory(const QString& category);
std::optional<ReportAgeGroup> reportAgeGroupFromCategory(const QString& category);

class DiagnosisClassifier {
  public:
    // Lowercase, punctuation-normalized diagnosis text with common spelling fixes.
    static QString normalize(const QString& diagnosis);
    // All report categories matched by a diagnosis (including selected-case helper keys).
    static QStringList categoriesFor(const QString& diagnosis);
    static bool matches(const QString& diagnosis, const QString& categoryKey);
    // Official HMIS register row labels that a stored diagnosis should be aggregated into.
    static QStringList hmisDiagnosisRowsFor(const QString& diagnosis,
                                            const QStringList& standardLabels);
    static QStringList ailmentKeys();
    static QStringList ailmentLabels();
};

ConsultationReportData buildConsultationReport(const HMISData& rows, int year, int month);
ConsultationReportData buildConsultationReport(const HMISData& rows, const ReferralData& referrals,
                                               int year, int month);
PeriodReportData buildPeriodReport(const QList<ConsultationReportData>& monthly, int year,
                                   int startMonth, int endMonth, bool annual);

#endif  // REPORTENGINE_H
