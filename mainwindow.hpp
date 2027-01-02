#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QListWidgetItem>
#include <QMainWindow>
#include <QSet>
#include <QTableWidget>
#include <QtSql/QSql>
#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlError>
#include <QtSql/QSqlQuery>

#include "database.hpp"
#include "register.hpp"

const QStringList diagnosisTableHeaders = {
    "0 - 28d(M)",  "0 - 28d(F)",    "29d - 4yrs(M)", "29d - 4yrs(F)", "5 - 9yrs(M)",
    "5 - 9yrs(F)", "10 - 19yrs(M)", "10 - 19yrs(F)", ">=20yrs(M)",    ">=20yrs(F)",
};

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class ConsultationReportWidget;
class PeriodReportWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

    Ui::MainWindow* ui;
    Database db;
    ConsultationReportWidget* consultationReport = nullptr;
    PeriodReportWidget* biAnnualReport = nullptr;
    PeriodReportWidget* annualReport = nullptr;
    bool consultationReportDirty = true;
    bool biAnnualReportDirty = true;
    bool annualReportDirty = true;
    QList<Diagnosis> diagnoses;
    QStringList diagnosisNames;
    QStringList bundledDiagnosisNames;
    QStringList standardDiagnosisNames;
    QSet<QString> standardDiagnosisKeys;

    QList<QString> matchingDiagnoses;
    QString diagnosisQuery;

    int currentYear = 0;
    int currentMonth = 0;

    // Holds data for attandances
    StatsMap attendanceStats;

    // Holds data for diagnoses per month
    StatsMap diagnosisStats;

    static void initializeTableWidget(QTableWidget* w, int rowCount);
    void populateAttendances(int year, int month);
    void populateDiagnoses(int year, int month);
    void populateReferrals(int year, int month);
    void refreshReports();
    void refreshVisibleReport();
    void reloadDiagnosesFromDatabase();
    void connectSignals();
    void updateMonthNavigation();

    // Initialialize the UI
    void initUI();
    void setDiagnosisTableItem(int row, int column, int number);
    void setAttendenceTableItem(int row, int column, int number);

  public:
    explicit MainWindow(Database& conn, QWidget* parent = nullptr);
    ~MainWindow() override;

    // public members
    void filterDiagnoses(const QString& query);

  private slots:
    void onResetForm();
    void onSave();
    void onSaveReferral();
    void diagnosisQueryChanged(const QString& query);
    void addToSelectedDiagnoses(QListWidgetItem* item);
    void removeFromSelectedDiagnoses(QListWidgetItem* item);
    void onDateChanged(const QDate& date);
    void onPreviousMonth();
    void onNextMonth();
    void onViewRegister();
    void onImportRegisterOcr();
    void onRegisterEntry();
    void toggleHideEmptyHiagnoses(Qt::CheckState state);
    void filterVisibleDiagnoses(const QString& query);
    void applyDiagnosisTableFilters();
    [[nodiscard]] bool isStandardDiagnosis(const QString& name) const;
    void toggleExcludeNonStandardDiagnoses(Qt::CheckState state);
    void onViewDiagnoses();
    void onAddDiagnosis();
};

#endif  // MAINWINDOW_H
