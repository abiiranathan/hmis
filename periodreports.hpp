#ifndef PERIODREPORTS_H
#define PERIODREPORTS_H

#include <QWidget>
#include <cstdint>
#include "database.hpp"
#include "reportengine.hpp"

class QLabel;
class QPushButton;
class QTextBrowser;

class PeriodReportWidget : public QWidget {
    Q_OBJECT

  public:
    enum class Mode : std::uint8_t { Biannual, Annual };

  private:
    Database& m_db;
    Mode m_mode;
    QLabel* m_periodLabel = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QTextBrowser* m_view = nullptr;
    PeriodReportData m_report;

    void refreshHtml();
    void exportReport();

  public:
    explicit PeriodReportWidget(Database& db, Mode mode, QWidget* parent = nullptr);

    void setPeriod(int year, int month);
    [[nodiscard]] const PeriodReportData& report() const { return m_report; }
};

#endif  // PERIODREPORTS_H
