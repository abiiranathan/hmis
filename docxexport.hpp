#ifndef DOCXEXPORT_H
#define DOCXEXPORT_H

#include <QString>

struct ConsultationReportData;
struct PeriodReportData;
struct AntenatalReportData;
struct MchReportData;

// Writes reports as self-contained .docx packages.
bool exportConsultationReportToDocx(const QString& filePath, const ConsultationReportData& report,
                                    QString* errorMessage = nullptr);
bool exportBiannualReportToDocx(const QString& filePath, const PeriodReportData& report,
                                QString* errorMessage = nullptr);
bool exportAnnualReportToDocx(const QString& filePath, const PeriodReportData& report,
                              QString* errorMessage = nullptr);
bool exportAntenatalReportToDocx(const QString& filePath, const AntenatalReportData& report,
                                 QString* errorMessage = nullptr);
bool exportMchReportToDocx(const QString& filePath, const MchReportData& report,
                           QString* errorMessage = nullptr);

#endif  // DOCXEXPORT_H
