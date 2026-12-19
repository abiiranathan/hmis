#ifndef DOCXEXPORT_H
#define DOCXEXPORT_H

#include <QString>

struct ConsultationReportData;
struct PeriodReportData;

// Writes reports as self-contained .docx packages.
bool exportConsultationReportToDocx(const QString& filePath,
                                    const ConsultationReportData& report,
                                    QString* errorMessage = nullptr);
bool exportBiannualReportToDocx(const QString& filePath, const PeriodReportData& report,
                                QString* errorMessage = nullptr);
bool exportAnnualReportToDocx(const QString& filePath, const PeriodReportData& report,
                              QString* errorMessage = nullptr);

#endif  // DOCXEXPORT_H
