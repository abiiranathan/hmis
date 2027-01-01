#ifndef CONSULTATIONREPORT_H
#define CONSULTATIONREPORT_H

#include <QWidget>
#include "database.hpp"
#include "reportengine.hpp"

class QLabel;
class QPushButton;
class QTextBrowser;
class QVBoxLayout;

class ConsultationReportWidget : public QWidget {
    Q_OBJECT

    Database& m_db;
    QVBoxLayout* m_layout = nullptr;
    QLabel* m_periodLabel = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QTextBrowser* m_view = nullptr;
    ConsultationReportData m_report;

    void refreshHtml();
    void exportReport();

  public:
    explicit ConsultationReportWidget(Database& db, QWidget* parent = nullptr);
    void setReferralWidget(QWidget* widget);

    void setPeriod(int year, int month);
    [[nodiscard]] const ConsultationReportData& report() const { return m_report; }
};

#endif  // CONSULTATIONREPORT_H
