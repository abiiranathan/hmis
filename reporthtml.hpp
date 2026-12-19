#ifndef REPORTHTML_H
#define REPORTHTML_H

#include <QString>

#include "reportengine.hpp"

QString consultationReportHtml(const ConsultationReportData& report);
QString biannualReportHtml(const PeriodReportData& report);
QString annualReportHtml(const PeriodReportData& report);

#endif  // REPORTHTML_H
