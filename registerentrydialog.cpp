#include "registerentrydialog.hpp"

#include <QComboBox>
#include <QCompleter>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <algorithm>

#include "database.hpp"

namespace {

const QStringList& entryAgeCategories() {
    static const QStringList categories = {
        QStringLiteral("0 - 28 days"),
        QStringLiteral("29 days - 4 years"),
        QStringLiteral("5 years"),
        QStringLiteral("5 - 9 years"),
        QStringLiteral("6 - 9 years"),
        QStringLiteral("10 - 19 years"),
        QStringLiteral("20 years and above"),
    };
    return categories;
}

}  // namespace

RegisterEntryDialog::RegisterEntryDialog(Database& db, const QStringList& standardDiagnoses,
                                         int year, int month, QWidget* parent)
    : QDialog(parent),
      m_db(db),
      m_mapper(standardDiagnoses),
      m_standardDiagnoses(standardDiagnoses),
      m_year(year),
      m_month(month) {
    setWindowTitle(
        QStringLiteral("Register Entry - %1/%2").arg(month, 2, 10, QChar('0')).arg(year));
    resize(1080, 700);
    setMinimumSize(860, 560);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    auto* topRow = new QHBoxLayout();
    auto* startIpLabel = new QLabel(QStringLiteral("Starting IP:"), this);
    m_startIpEdit = new QLineEdit(this);
    m_startIpEdit->setFixedWidth(90);
    m_startIpEdit->setText(nextIpPreview());
    m_startIpEdit->setToolTip(
        QStringLiteral("IP number assigned to the first filled row; increments for each filled "
                       "row."));
    auto* hintLabel =
        new QLabel(QStringLiteral("Fill any of the %1 rows and submit. Blank rows are skipped.")
                       .arg(kRowCount),
                   this);
    hintLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel = new QLabel(QStringLiteral("Ready."), this);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    topRow->addWidget(startIpLabel);
    topRow->addWidget(m_startIpEdit);
    topRow->addSpacing(8);
    topRow->addWidget(hintLabel);
    topRow->addStretch();
    topRow->addWidget(m_statusLabel);
    mainLayout->addLayout(topRow);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("#"),
        QStringLiteral("IP Number"),
        QStringLiteral("Age Category"),
        QStringLiteral("Sex"),
        QStringLiteral("Attendance"),
        QStringLiteral("Diagnosis"),
    });
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setDefaultSectionSize(40);
    m_table->setRowCount(kRowCount);
    QHeaderView* header = m_table->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::Fixed);
    m_table->setColumnWidth(0, 36);
    header->setSectionResizeMode(1, QHeaderView::Fixed);
    m_table->setColumnWidth(1, 84);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    m_table->setColumnWidth(2, 152);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->setColumnWidth(3, 104);
    header->setSectionResizeMode(4, QHeaderView::Fixed);
    m_table->setColumnWidth(4, 112);
    header->setSectionResizeMode(5, QHeaderView::Stretch);

    for (int rowIndex = 0; rowIndex < kRowCount; ++rowIndex) {
        auto* numberItem = new QTableWidgetItem(QString::number(rowIndex + 1));
        numberItem->setFlags(numberItem->flags() & ~Qt::ItemIsEditable);
        numberItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(rowIndex, 0, numberItem);

        auto* ipItem = new QTableWidgetItem();
        ipItem->setFlags(ipItem->flags() & ~Qt::ItemIsEditable);
        ipItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(rowIndex, 1, ipItem);

        RowWidgets widgets;
        widgets.ipItem = ipItem;

        widgets.ageCombo = new QComboBox(m_table);
        widgets.ageCombo->addItem(QStringLiteral("(select)"), QString());
        for (const QString& category : entryAgeCategories()) {
            widgets.ageCombo->addItem(category, category);
        }
        m_table->setCellWidget(rowIndex, 2, widgets.ageCombo);

        widgets.sexCombo = new QComboBox(m_table);
        widgets.sexCombo->addItem(QStringLiteral("(select)"), QString());
        widgets.sexCombo->addItem(QStringLiteral("Male"), QStringLiteral("Male"));
        widgets.sexCombo->addItem(QStringLiteral("Female"), QStringLiteral("Female"));
        widgets.sexCombo->setCurrentIndex(widgets.sexCombo->findData(QStringLiteral("Female")));
        m_table->setCellWidget(rowIndex, 3, widgets.sexCombo);

        widgets.attendanceCombo = new QComboBox(m_table);
        widgets.attendanceCombo->addItem(QStringLiteral("(select)"), QString());
        widgets.attendanceCombo->addItem(QStringLiteral("YES"), QStringLiteral("YES"));
        widgets.attendanceCombo->addItem(QStringLiteral("NO"), QStringLiteral("NO"));
        widgets.attendanceCombo->setCurrentIndex(
            widgets.attendanceCombo->findData(QStringLiteral("YES")));
        m_table->setCellWidget(rowIndex, 4, widgets.attendanceCombo);

        widgets.diagnosisEdit = new QLineEdit(m_table);
        widgets.diagnosisEdit->setPlaceholderText(QStringLiteral("Diagnosis (comma separated)"));
        widgets.diagnosisEdit->setToolTip(
            QStringLiteral("Standard diagnosis name(s), comma separated. Free text is mapped using "
                           "the diagnosis aliases on submit."));
        auto* completer = new QCompleter(m_standardDiagnoses, widgets.diagnosisEdit);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setCompletionMode(QCompleter::PopupCompletion);
        widgets.diagnosisEdit->setCompleter(completer);
        m_table->setCellWidget(rowIndex, 5, widgets.diagnosisEdit);

        connect(widgets.ageCombo, &QComboBox::currentIndexChanged, this,
                [this](int /*index*/) { updateIpDisplay(); });
        connect(widgets.sexCombo, &QComboBox::currentIndexChanged, this,
                [this](int /*index*/) { updateIpDisplay(); });
        connect(widgets.attendanceCombo, &QComboBox::currentIndexChanged, this,
                [this](int /*index*/) { updateIpDisplay(); });
        connect(widgets.diagnosisEdit, &QLineEdit::textChanged, this,
                [this](const QString& /*text*/) { updateIpDisplay(); });

        m_rows.append(widgets);
    }
    connect(m_startIpEdit, &QLineEdit::textChanged, this,
            [this](const QString& /*text*/) { updateIpDisplay(); });

    mainLayout->addWidget(m_table, 1);

    auto* footer = new QHBoxLayout();
    m_clearButton = new QPushButton(QStringLiteral("Clear Rows"), this);
    m_closeButton = new QPushButton(QStringLiteral("Close"), this);
    m_submitButton = new QPushButton(QStringLiteral("Submit Rows"), this);
    m_submitButton->setDefault(true);
    footer->addWidget(m_clearButton);
    footer->addStretch();
    footer->addWidget(m_closeButton);
    footer->addWidget(m_submitButton);
    mainLayout->addLayout(footer);

    connect(m_clearButton, &QPushButton::clicked, this, &RegisterEntryDialog::clearRows);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_submitButton, &QPushButton::clicked, this, &RegisterEntryDialog::submitRows);

    updateIpDisplay();
}

RegisterEntryDialog::~RegisterEntryDialog() = default;

QString RegisterEntryDialog::nextIpPreview() const {
    QString next = m_db.nextIPNumber(m_year, m_month);
    if (next.trimmed().isEmpty()) {
        next = QStringLiteral("001");
    }
    return next;
}

bool RegisterEntryDialog::rowHasData(const RowWidgets& row) {
    const bool defaultSex = row.sexCombo != nullptr &&
                            row.sexCombo->currentData().toString() == QStringLiteral("Female");
    const bool defaultAttendance =
        row.attendanceCombo != nullptr &&
        row.attendanceCombo->currentData().toString() == QStringLiteral("YES");
    return (row.ageCombo != nullptr && row.ageCombo->currentIndex() > 0) || !defaultSex ||
           !defaultAttendance ||
           (row.diagnosisEdit != nullptr && !row.diagnosisEdit->text().trimmed().isEmpty());
}

void RegisterEntryDialog::updateIpDisplay() {
    const QString startText = m_startIpEdit->text().trimmed();
    bool ok = false;
    int nextValue = startText.toInt(&ok);
    const bool validStart = ok && nextValue > 0;
    const int width = std::max(3, static_cast<int>(startText.size()));

    for (const RowWidgets& row : m_rows) {
        if (row.ipItem == nullptr) {
            continue;
        }
        if (!validStart || !rowHasData(row)) {
            row.ipItem->setText(QString());
            continue;
        }
        row.ipItem->setText(QString::number(nextValue).rightJustified(width, QChar('0')));
        ++nextValue;
    }
}

QStringList RegisterEntryDialog::rowDiagnoses(const RowWidgets& row, QString* error) const {
    const QString text =
        row.diagnosisEdit != nullptr ? row.diagnosisEdit->text().trimmed() : QString();
    if (text.isEmpty()) {
        return {};
    }

    const QString simplified = text.simplified();
    for (const QString& standard : m_standardDiagnoses) {
        if (standard.simplified().compare(simplified, Qt::CaseInsensitive) == 0) {
            return {standard};
        }
    }

    QStringList diagnoses;
    for (const QString& phrase : splitDiagnosisPhrases(text)) {
        const QString mapped = m_mapper.mapPhrase(phrase);
        if (mapped.isEmpty()) {
            if (error != nullptr) {
                *error = QStringLiteral("Unknown diagnosis \"%1\"").arg(phrase);
            }
            return {};
        }
        if (!diagnoses.contains(mapped)) {
            diagnoses.append(mapped);
        }
    }
    return diagnoses;
}

void RegisterEntryDialog::clearRowFields() {
    for (const RowWidgets& row : m_rows) {
        if (row.ageCombo != nullptr) {
            row.ageCombo->setCurrentIndex(0);
        }
        if (row.sexCombo != nullptr) {
            row.sexCombo->setCurrentIndex(row.sexCombo->findData(QStringLiteral("Female")));
        }
        if (row.attendanceCombo != nullptr) {
            row.attendanceCombo->setCurrentIndex(
                row.attendanceCombo->findData(QStringLiteral("YES")));
        }
        if (row.diagnosisEdit != nullptr) {
            row.diagnosisEdit->clear();
        }
    }
}

void RegisterEntryDialog::clearRows() {
    clearRowFields();
    updateIpDisplay();
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(QStringLiteral("Rows cleared."));
}

void RegisterEntryDialog::resetForm() {
    clearRowFields();
    m_startIpEdit->setText(nextIpPreview());
    updateIpDisplay();
    m_table->clearSelection();
    m_table->setCurrentCell(-1, -1);
    if (!m_rows.isEmpty() && m_rows.first().ageCombo != nullptr) {
        m_rows.first().ageCombo->setFocus();
    }
}

void RegisterEntryDialog::submitRows() {
    struct PendingRow {
        int tableRow = -1;
        QString ageCategory;
        QString sex;
        QString attendance;
        QStringList diagnoses;
    };

    QList<PendingRow> pending;
    for (int i = 0; i < m_rows.size(); ++i) {
        const RowWidgets& row = m_rows.at(i);
        if (!rowHasData(row)) {
            continue;
        }
        PendingRow pendingRow;
        pendingRow.tableRow = i;
        pendingRow.ageCategory =
            row.ageCombo != nullptr ? row.ageCombo->currentData().toString() : QString();
        pendingRow.sex =
            row.sexCombo != nullptr ? row.sexCombo->currentData().toString() : QString();
        pendingRow.attendance = row.attendanceCombo != nullptr
                                    ? row.attendanceCombo->currentData().toString()
                                    : QString();

        QString error;
        pendingRow.diagnoses = rowDiagnoses(row, &error);
        if (!error.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(this, QStringLiteral("Invalid Row"),
                                 QStringLiteral("Row %1: %2").arg(i + 1).arg(error));
            return;
        }
        if (pendingRow.ageCategory.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(this, QStringLiteral("Invalid Row"),
                                 QStringLiteral("Row %1 has no age category selected.").arg(i + 1));
            return;
        }
        if (pendingRow.sex.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(this, QStringLiteral("Invalid Row"),
                                 QStringLiteral("Row %1 has no sex selected.").arg(i + 1));
            return;
        }
        if (pendingRow.attendance.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(
                this, QStringLiteral("Invalid Row"),
                QStringLiteral("Row %1 has no attendance status selected.").arg(i + 1));
            return;
        }
        pending.append(pendingRow);
    }

    if (pending.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Submit Rows"),
                             QStringLiteral("Enter at least one row first."));
        return;
    }

    const QString startIpText = m_startIpEdit->text().trimmed();
    bool ipOk = false;
    int nextIpValue = startIpText.toInt(&ipOk);
    if (startIpText.isEmpty() || !ipOk || nextIpValue <= 0) {
        m_startIpEdit->setFocus();
        QMessageBox::warning(
            this, QStringLiteral("Starting IP"),
            QStringLiteral("Enter a numeric starting IP number, for example 001."));
        return;
    }
    const int ipWidth = std::max(3, static_cast<int>(startIpText.size()));

    int emptyDiagnosisCount = 0;
    for (const PendingRow& row : pending) {
        if (row.diagnoses.isEmpty()) {
            ++emptyDiagnosisCount;
        }
    }
    if (emptyDiagnosisCount > 0) {
        const auto answer = QMessageBox::question(
            this, QStringLiteral("Submit Rows"),
            QStringLiteral("%1 row(s) have no diagnosis and will be saved without a diagnosis.\n\n"
                           "Continue?")
                .arg(emptyDiagnosisCount),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return;
        }
    }

    QStringList allDiagnoses;
    for (const PendingRow& row : pending) {
        allDiagnoses.append(row.diagnoses);
    }
    if (!allDiagnoses.isEmpty()) {
        m_db.insertMissingDiagnoses(allDiagnoses);
    }

    int savedCount = 0;
    int failedRow = -1;
    for (const PendingRow& row : pending) {
        const QString ipNumber = QString::number(nextIpValue).rightJustified(ipWidth, QChar('0'));
        const NewHMISData hmisRow = {
            .ageCategory = row.ageCategory,
            .sex = row.sex,
            .newAttendance = row.attendance,
            .diagnoses = row.diagnoses,
            .ipNumber = ipNumber,
            .month = m_month,
            .year = m_year,
        };
        if (!m_db.saveNewRow(hmisRow)) {
            failedRow = row.tableRow;
            break;
        }
        ++savedCount;
        ++nextIpValue;
    }

    if (savedCount == pending.size()) {
        resetForm();
        m_statusLabel->setStyleSheet(QStringLiteral("color: #047857;"));
        m_statusLabel->setText(QStringLiteral("Saved %1 row(s) into %2/%3. Form cleared.")
                                   .arg(savedCount)
                                   .arg(m_month, 2, 10, QChar('0'))
                                   .arg(m_year));
        emit rowsSaved(m_year, m_month);
        return;
    }

    if (savedCount > 0) {
        emit rowsSaved(m_year, m_month);
        resetForm();
    }
    const QString message =
        failedRow >= 0 ? QStringLiteral(
                             "Row %1 could not be saved. %2 row(s) were saved before the error.\n\n"
                             "Check the IP numbers and try again for the remaining rows.")
                             .arg(failedRow + 1)
                             .arg(savedCount)
                       : QStringLiteral("No rows were saved.");
    m_statusLabel->setStyleSheet(QStringLiteral("color: #b91c1c;"));
    m_statusLabel->setText(QStringLiteral("Submit failed."));
    QMessageBox::critical(this, QStringLiteral("Submit Error"), message);
}
