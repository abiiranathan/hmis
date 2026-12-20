#ifndef ANTENATALREPORT_H
#define ANTENATALREPORT_H

#include <QList>
#include <QString>

#include "AntenatalVisit.hpp"

struct AntenatalIndicator {
    QString label;
    int count = 0;
};

struct AntenatalReportData {
    int year = 0;
    int month = 0;

    int totalAncVisits = 0;
    int anc1stVisitCount = 0;
    int anc4PlusVisitCount = 0;
    int referralsToUnit = 0;
    int referralsFromUnit = 0;
    int ipt1AndIpt2Doses = 0;
    int ironFolicAcidOnAnc1stVisit = 0;
    int freeItnsDuringAnc = 0;
    int syphilisTested = 0;
    int syphilisPositive = 0;
    int hivTested = 0;
    int hivPositive = 0;
    int hivPositiveKnewStatusBeforeAnc1 = 0;
    int givenArvsProphylaxis = 0;

    QList<AntenatalVisit> records;

    [[nodiscard]] QString periodLabel() const;
};

AntenatalReportData buildAntenatalReport(const AntenatalData& records, int year, int month);
QList<AntenatalIndicator> antenatalIndicators(const AntenatalReportData& report);
QString antenatalReportHtml(const AntenatalReportData& report);

#endif  // ANTENATALREPORT_H
