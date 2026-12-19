#ifndef CONSULTATIONREPORT_H
#define CONSULTATIONREPORT_H

#include <QWidget>
#include "database.hpp"
#include "reportengine.hpp"

class QLabel;
class QPushButton;
class QTextBrowser;

class ConsultationReportWidget : public QWidget {
    Q_OBJECT

    Database& m_db;
    QLabel* m_periodLabel    = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QTextBrowser* m_view     = nullptr;
    ConsultationReportData m_report;

    void refreshHtml();
    void exportReport();

public:
    explicit ConsultationReportWidget(Database& db, QWidget* parent = nullptr);

    void setPeriod(int year, int month);
    [[nodiscard]] const ConsultationReportData& report() const { return m_report; }
};

#endif  // CONSULTATIONREPORT_H
