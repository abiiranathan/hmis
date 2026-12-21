#ifndef MCHREPORT_H
#define MCHREPORT_H

#include <array>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

#include "AntenatalVisit.hpp"

inline constexpr int kMchAgeGroupCount = 5;
inline constexpr int kYccAgeGroupCount = 7;
inline constexpr int kMchAntigenCount = 6;

struct MchSexCount {
    int male = 0;
    int female = 0;

    [[nodiscard]] int total() const { return male + female; }
};

using MchAgeCounts = std::array<int, kMchAgeGroupCount>;
using MchYccAgeRows = std::array<MchSexCount, kYccAgeGroupCount>;
using MchImmunizationRows =
    std::array<std::array<MchSexCount, kMchAntigenCount>, kYccAgeGroupCount>;

struct MchFamilyPlanning {
    int emergencyContraceptives = 0;
    int combinedOral = 0;
    int injections3Month = 0;
    int implants3Year = 0;
    int implants5Year = 0;
    int iuds = 0;
    int iudRemovals = 0;
    int implantRemovals = 0;
    MchAgeCounts clientsByAge{};

    [[nodiscard]] int totalServed() const;
};

struct MchMaternity {
    int admitted = 0;
    int referred = 0;
    MchAgeCounts deliveredByAge{};
    int referredCsection = 0;
    int referredComplications = 0;
    int infantsReferred = 0;
    int postnatalReturns = 0;
    QString summary;
    QString cases;

    [[nodiscard]] int deliveredTotal() const;
};

struct MchScreeningRow {
    int stat = 0;
    int outreach = 0;
    int positive = 0;
};

struct MchScreening {
    MchScreeningRow malaria;
    MchScreeningRow uti;
    MchScreeningRow hiv;
    MchScreeningRow anaemia;
    MchScreeningRow hivPositiveNewborns;
};

struct MchNarratives {
    QString intro;
    QString familyPlanning;
    QString antenatal;
    QString ycc;
    QString homeVisit;
    QString closingRemarks;
};

struct MchAncSummary {
    int firstVisit = 0;
    int secondVisit = 0;
    int thirdVisit = 0;
    int fourthVisit = 0;
    int fifthPlusVisit = 0;
    int total = 0;
    MchAgeCounts mothersByAge{};
};

struct MchReportData {
    int year = 0;
    int month = 0;

    MchFamilyPlanning familyPlanning;
    MchMaternity maternity;
    MchScreening screening;
    MchYccAgeRows yccAttendance{};
    MchImmunizationRows immunization{};
    MchNarratives narratives;

    // Derived from the antenatal care register for the reporting month.
    MchAncSummary anc;

    [[nodiscard]] QString periodLabel() const;
};

struct MchLabeledCount {
    QString label;
    int count = 0;
};

MchReportData buildMchReport(const MchReportData& input, const AntenatalData& ancRecords);

QJsonObject mchReportToJson(const MchReportData& report);
MchReportData mchReportFromJson(const QJsonObject& json);

QStringList mchAgeGroupLabels();
QStringList mchYccAgeGroupLabels();
QStringList mchImmunizationAntigenLabels();

QList<MchLabeledCount> mchFamilyPlanningRows(const MchReportData& report);
QList<MchLabeledCount> mchAntenatalRows(const MchReportData& report);
QList<MchLabeledCount> mchMaternityServiceRows(const MchReportData& report);
QString mchIntroText(const MchReportData& report);
QString mchFamilyPlanningNarrative(const MchReportData& report);
QString mchAntenatalNarrative(const MchReportData& report);
QString mchMaternitySummary(const MchReportData& report);
QString mchYccNarrative(const MchReportData& report);

QString mchReportHtml(const MchReportData& report);

#endif  // MCHREPORT_H
