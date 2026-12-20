#ifndef ANTENATALCARE_H
#define ANTENATALCARE_H

#include <QHash>
#include <QWidget>

#include "AntenatalVisit.hpp"
#include "antenatalreport.hpp"

class Database;
class QDateEdit;
class QLabel;
class QPushButton;
class QTextBrowser;
class QToolButton;
class QValueAxis;

class AntenatalCareWidget : public QWidget {
    Q_OBJECT

  private:
    Database& m_db;
    int m_year = 0;
    int m_month = 0;
    AntenatalReportData m_report;

    QDateEdit* m_monthEdit = nullptr;
    QDateEdit* m_recordDateEdit = nullptr;
    QToolButton* m_prevBtn = nullptr;
    QToolButton* m_nextBtn = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_resetBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QTextBrowser* m_view = nullptr;
    QHash<QString, QWidget*> m_fields;

    void buildUi();
    void buildForm(QWidget* formContainer);
    void connectSignals();
    void resetForm();
    void updateRecordDateRange();
    void refreshReport();
    void onMonthChanged(const QDate& date);
    void stepMonth(int months);
    void saveRecord();
    void exportReport();

    [[nodiscard]] AntenatalVisit collectVisit() const;
    [[nodiscard]] QString fieldValue(const QString& key) const;

  public:
    explicit AntenatalCareWidget(Database& db, QWidget* parent = nullptr);
};

#endif  // ANTENATALCARE_H
