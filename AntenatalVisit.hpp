#ifndef ANTENATALVISIT_H
#define ANTENATALVISIT_H

#include <QList>
#include <QString>

// One row in the antenatal care (ANC) register for a single clinic encounter.
// Only fields needed to identify the record and calculate the monthly ANC report are stored.
struct AntenatalVisit {
    int id = 0;

    QString serialNo;
    QString clientNo;
    int age = 0;
    QString dateRecorded;

    QString ancVisit;
    QString referralStatus;
    QString iptDose;
    QString iron;
    QString folicAcid;
    QString freeLlin;
    QString syphilis;
    QString pmtctCode;
    QString art;
};

using AntenatalData = QList<AntenatalVisit>;

#endif  // ANTENATALVISIT_H
