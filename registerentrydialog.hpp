#ifndef REGISTERENTRYDIALOG_HPP
#define REGISTERENTRYDIALOG_HPP

#include <QDialog>
#include <QList>

#include "registerocr.hpp"

class Database;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;

class RegisterEntryDialog : public QDialog {
    Q_OBJECT

  public:
    RegisterEntryDialog(Database& db, const QStringList& standardDiagnoses, int year, int month,
                        QWidget* parent = nullptr);
    ~RegisterEntryDialog() override;

  signals:
    void rowsSaved(int year, int month);

  private:
    void submitRows();
    void clearRows();
    void updateIpDisplay();

    struct RowWidgets {
        QComboBox* ageCombo = nullptr;
        QComboBox* sexCombo = nullptr;
        QComboBox* attendanceCombo = nullptr;
        QLineEdit* diagnosisEdit = nullptr;
        QTableWidgetItem* ipItem = nullptr;
    };

    static constexpr int kRowCount = 13;

    [[nodiscard]] static bool rowHasData(const RowWidgets& row);
    [[nodiscard]] QStringList rowDiagnoses(const RowWidgets& row, QString* error) const;
    [[nodiscard]] QString nextIpPreview() const;
    void resetForm();
    void clearRowFields();

    Database& m_db;
    DiagnosisMapper m_mapper;
    QStringList m_standardDiagnoses;
    int m_year;
    int m_month;

    QList<RowWidgets> m_rows;
    QLineEdit* m_startIpEdit = nullptr;
    QTableWidget* m_table = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_submitButton = nullptr;
    QPushButton* m_clearButton = nullptr;
    QPushButton* m_closeButton = nullptr;
};

#endif  // REGISTERENTRYDIALOG_HPP
