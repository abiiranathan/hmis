#ifndef MCHCARE_H
#define MCHCARE_H

#include <array>
#include <QHash>
#include <QWidget>

#include "AntenatalVisit.hpp"
#include "mchreport.hpp"

class Database;
class QDateEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QShowEvent;
class QSpinBox;
class QTabWidget;
class QTextBrowser;
class QToolButton;

class MchCareWidget : public QWidget {
    Q_OBJECT

  private:
    Database& m_db;
    int m_year = 0;
    int m_month = 0;
    MchReportData m_report;
    AntenatalData m_ancRecords;

    QDateEdit* m_monthEdit = nullptr;
    QToolButton* m_prevBtn = nullptr;
    QToolButton* m_nextBtn = nullptr;
    QPushButton* m_saveBtn = nullptr;
    QPushButton* m_exportBtn = nullptr;
    QTextBrowser* m_view = nullptr;
    QTabWidget* m_formTabs = nullptr;

    QHash<QString, QSpinBox*> m_spins;
    QHash<QString, QPlainTextEdit*> m_texts;
    QHash<QString, QLabel*> m_labels;

    QLabel* m_fpTotalLabel = nullptr;
    std::array<QLabel*, kYccAgeGroupCount> m_yccAttendanceRowTotals{};
    QLabel* m_yccAttendanceGrandTotalLabel = nullptr;
    std::array<QLabel*, kYccAgeGroupCount> m_immunizationRowTotals{};
    std::array<QLabel*, kMchAntigenCount> m_immunizationColumnMaleTotals{};
    std::array<QLabel*, kMchAntigenCount> m_immunizationColumnFemaleTotals{};
    QLabel* m_immunizationGrandTotalLabel = nullptr;

    void buildUi();
    void buildFamilyPlanningTab(QWidget* container);
    void buildYccAttendanceTab(QWidget* container);
    void buildImmunizationTab(QWidget* container);
    void buildScreeningTab(QWidget* container);
    void connectSignals();

    void loadRecord();
    void populateReport(const MchReportData& report);
    [[nodiscard]] MchReportData collectReport() const;
    void updateDerivedLabels();
    void updateAncLabels(const MchAncSummary& anc);
    void refreshPreview();

    void onMonthChanged(const QDate& date);
    void stepMonth(int months);
    void saveRecord();
    void exportReport();

    [[nodiscard]] int spinValue(const QString& key) const;
    void setSpinValue(const QString& key, int value);
    [[nodiscard]] QString textValue(const QString& key) const;
    void setTextValue(const QString& key, const QString& value);

  protected:
    void showEvent(QShowEvent* event) override;

  public:
    explicit MchCareWidget(Database& db, QWidget* parent = nullptr);
};

#endif  // MCHCARE_H
