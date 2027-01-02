#ifndef REGISTERIMPORTDIALOG_HPP
#define REGISTERIMPORTDIALOG_HPP

#include <QDialog>
#include <QImage>
#include <QList>

#include "llmocr.hpp"
#include "registerocr.hpp"

class Database;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTableWidgetItem;

class RegisterImportDialog : public QDialog {
    Q_OBJECT

  public:
    RegisterImportDialog(Database& db, const QStringList& standardDiagnoses, int year, int month,
                         QWidget* parent = nullptr);
    ~RegisterImportDialog() override;

    [[nodiscard]] bool savedAnyRows() const { return m_savedAny; }

  private:
    struct ImportRow {
        OcrRowResult ocr;
        QTableWidgetItem* includeItem = nullptr;
        QComboBox* ageCombo = nullptr;
        QComboBox* sexCombo = nullptr;
        QComboBox* attendanceCombo = nullptr;
        QLineEdit* diagnosisEdit = nullptr;
        QTableWidgetItem* noteItem = nullptr;
    };

    void chooseLeftImage();
    void chooseRightImage();
    void captureFromPhone();
    void processPhotos();
    void saveRows();
    void configureLlm();
    void setImage(bool left, const QImage& image, const QString& sourceLabel);
    void populateTable();
    void clearTable();
    void updateSummary();
    void setBusy(bool busy);
    [[nodiscard]] QString nextIpPreview() const;
    [[nodiscard]] QStringList rowDiagnoses(const ImportRow& row, QString* error) const;

    Database& m_db;
    DiagnosisMapper m_mapper;
    QStringList m_standardDiagnoses;
    LlmOcrSettings m_llmSettings;
    int m_year;
    int m_month;

    QImage m_leftImage;
    QImage m_rightImage;
    QString m_leftSource;
    QString m_rightSource;
    QList<ImportRow> m_rows;

    QLabel* m_leftLabel = nullptr;
    QLabel* m_rightLabel = nullptr;
    QLabel* m_statusLabel = nullptr;
    QLabel* m_summaryLabel = nullptr;
    QTableWidget* m_table = nullptr;
    QLineEdit* m_startIpEdit = nullptr;
    QSpinBox* m_leftOffsetSpin = nullptr;
    QSpinBox* m_rightOffsetSpin = nullptr;
    QPushButton* m_processButton = nullptr;
    QPushButton* m_saveButton = nullptr;
    QPushButton* m_leftButton = nullptr;
    QPushButton* m_rightButton = nullptr;
    QPushButton* m_phoneButton = nullptr;
    QPushButton* m_llmSettingsButton = nullptr;
    QPushButton* m_closeButton = nullptr;

    bool m_savedAny = false;
    bool m_processing = false;
};

#endif  // REGISTERIMPORTDIALOG_HPP
