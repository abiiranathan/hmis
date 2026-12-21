#include "antenatalcare.hpp"

#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

#include "database.hpp"
#include "docxexport.hpp"

namespace {

using ComboOptions = QList<QPair<QString, QString>>;

const QDate kUnsetDate(1900, 1, 1);

ComboOptions yesNoOptions() {
    return {{QStringLiteral("Yes"), QStringLiteral("Yes")},
            {QStringLiteral("No"), QStringLiteral("No")}};
}

}  // namespace

AntenatalCareWidget::AntenatalCareWidget(Database& db, QWidget* parent)
    : QWidget(parent), m_db(db) {
    const QDate today = QDate::currentDate();
    m_year = today.year();
    m_month = today.month();

    buildUi();
    connectSignals();
    resetForm();
    refreshReport();
}

void AntenatalCareWidget::buildUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(6);

    auto* toolbar = new QHBoxLayout();
    auto* titleLabel = new QLabel("Antenatal Care", this);
    titleLabel->setStyleSheet("font-weight: bold; font-size: 12pt; color: #115e59;");
    toolbar->addWidget(titleLabel);
    toolbar->addSpacing(12);
    toolbar->addWidget(new QLabel("ANC report month:", this));

    m_prevBtn = new QToolButton(this);
    m_prevBtn->setText(QStringLiteral("◀"));
    m_prevBtn->setToolTip("Previous month");

    m_monthEdit = new QDateEdit(this);
    m_monthEdit->setDisplayFormat("MMMM yyyy");
    m_monthEdit->setCalendarPopup(true);
    m_monthEdit->setDate(QDate(m_year, m_month, 1));

    m_nextBtn = new QToolButton(this);
    m_nextBtn->setText(QStringLiteral("▶"));
    m_nextBtn->setToolTip("Next month");

    toolbar->addWidget(m_prevBtn);
    toolbar->addWidget(m_monthEdit);
    toolbar->addWidget(m_nextBtn);
    toolbar->addStretch();

    m_exportBtn = new QPushButton("Export to DOCX", this);
    toolbar->addWidget(m_exportBtn);
    rootLayout->addLayout(toolbar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    auto* leftPanel = new QWidget(splitter);
    auto* leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(6);

    auto* formScroll = new QScrollArea(leftPanel);
    formScroll->setWidgetResizable(true);
    formScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    formScroll->setFrameShape(QFrame::StyledPanel);

    auto* formContainer = new QWidget(formScroll);
    auto* formLayout = new QVBoxLayout(formContainer);
    formLayout->setContentsMargins(6, 6, 6, 6);
    formLayout->setSpacing(8);
    buildForm(formContainer);
    formScroll->setWidget(formContainer);
    leftLayout->addWidget(formScroll, 1);

    auto* buttonRow = new QHBoxLayout();
    m_resetBtn = new QPushButton("Reset Form", leftPanel);
    m_saveBtn = new QPushButton("Save ANC Record", leftPanel);
    m_saveBtn->setDefault(true);
    buttonRow->addWidget(m_resetBtn);
    buttonRow->addStretch();
    buttonRow->addWidget(m_saveBtn);
    leftLayout->addLayout(buttonRow);

    auto* rightPanel = new QWidget(splitter);
    auto* rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(4);

    m_view = new QTextBrowser(rightPanel);
    m_view->setOpenExternalLinks(false);
    rightLayout->addWidget(m_view, 1);

    splitter->addWidget(leftPanel);
    splitter->addWidget(rightPanel);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({460, 700});
    rootLayout->addWidget(splitter, 1);
}

void AntenatalCareWidget::buildForm(QWidget* formContainer) {
    auto* formLayout = static_cast<QVBoxLayout*>(formContainer->layout());

    auto* group = new QGroupBox("ANC Record", formContainer);
    group->setStyleSheet("QGroupBox { font-weight: bold; }");
    auto* form = new QFormLayout(group);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    formLayout->addWidget(group);

    const auto addLine = [&](const QString& label, const QString& key,
                             const QString& placeholder = QString()) {
        auto* edit = new QLineEdit(formContainer);
        edit->setPlaceholderText(placeholder);
        form->addRow(label, edit);
        m_fields.insert(key, edit);
    };

    const auto addCombo = [&](const QString& label, const QString& key, const ComboOptions& options,
                              const QString& defaultData) {
        auto* combo = new QComboBox(formContainer);
        for (const auto& option : options) {
            combo->addItem(option.first, option.second);
        }
        combo->setProperty("defaultData", defaultData);
        const int defaultIndex = combo->findData(defaultData);
        combo->setCurrentIndex(defaultIndex >= 0 ? defaultIndex : 0);
        form->addRow(label, combo);
        m_fields.insert(key, combo);
    };

    m_recordDateEdit = new QDateEdit(formContainer);
    m_recordDateEdit->setCalendarPopup(true);
    m_recordDateEdit->setDisplayFormat("yyyy-MM-dd");
    m_recordDateEdit->setDate(QDate::currentDate());
    form->addRow("Date Recorded *", m_recordDateEdit);
    m_fields.insert("date_recorded", m_recordDateEdit);

    addLine("Serial No *", "serial_no", "e.g. 001");
    addLine("Client No / ANC No *", "client_no", "Client number on ANC card");

    auto* ageSpin = new QSpinBox(formContainer);
    ageSpin->setRange(0, 120);
    ageSpin->setSpecialValueText("Not recorded");
    ageSpin->setValue(0);
    form->addRow("Age (years) *", ageSpin);
    m_fields.insert("age", ageSpin);

    addCombo("ANC Visit", "anc_visit",
             {{"Visit 1", "1"},
              {"Visit 2", "2"},
              {"Visit 3", "3"},
              {"Visit 4", "4"},
              {"Visit 5", "5"},
              {"Visit 6", "6"},
              {"Visit 7", "7"},
              {"Visit 8", "8"},
              {"Visit 9", "9"},
              {"Visit 10", "10"}},
             "1");
    addCombo("Referral Status", "referral_status",
             {{"Not a referral", ""},
              {"Referred in (REF IN)", "REF IN"},
              {"Referred out (REF OUT)", "REF OUT"},
              {"Counter-referral (C/REF)", "C/REF"}},
             "");
    addCombo("IPT Dose", "ipt_dose",
             {{"Not given", ""},
              {"IPT 1", "1"},
              {"IPT 2", "2"},
              {"IPT 3", "3"},
              {"IPT 4", "4"},
              {"IPT 5", "5"},
              {"IPT 6", "6"},
              {"IPT 7", "7"},
              {"IPT 8", "8"}},
             "");
    addCombo("Iron Supplementation", "iron", yesNoOptions(), "No");
    addCombo("Folic Acid", "folic_acid", yesNoOptions(), "No");
    addCombo("Given Free LLIN?", "free_llin", yesNoOptions(), "No");
    addCombo("Syphilis Test", "syphilis",
             {{"NT - Not tested", "NT"},
              {"NR - Negative", "NR"},
              {"Rx - Positive, treatment started", "Rx"},
              {"+Ve - Positive, treatment not started", "+Ve"}},
             "NT");
    addCombo("eMTCT Code", "pmtct_code",
             {{"C - Counselled only", "C"},
              {"T - Tested", "T"},
              {"TR - Tested negative", "TR"},
              {"TRR - Tested positive", "TRR"},
              {"TRRK - Known HIV positive", "TRRK"},
              {"TRRD - Revisit known positive", "TRRD"},
              {"TR√ - Revisit negative", "TR√"},
              {"TRR√ - Revisit positive", "TRR√"}},
             "C");
    addCombo("ART Regimen", "art",
             {{"Not on ARVs", ""},
              {"TDF/3TC/DTG", "TDF/3TC/DTG"},
              {"TDF/3TC/EFV", "TDF/3TC/EFV"},
              {"TDF/FTC/DTG", "TDF/FTC/DTG"},
              {"TDF/FTC/EFV", "TDF/FTC/EFV"},
              {"AZT/3TC/NVP", "AZT/3TC/NVP"},
              {"AZT/3TC/DTG", "AZT/3TC/DTG"},
              {"ABC/3TC/DTG", "ABC/3TC/DTG"}},
             "");
}

void AntenatalCareWidget::connectSignals() {
    connect(m_monthEdit, &QDateEdit::dateChanged, this, &AntenatalCareWidget::onMonthChanged);
    connect(m_exportBtn, &QPushButton::clicked, this, &AntenatalCareWidget::exportReport);
    connect(m_saveBtn, &QPushButton::clicked, this, &AntenatalCareWidget::saveRecord);
    connect(m_resetBtn, &QPushButton::clicked, this, &AntenatalCareWidget::resetForm);
    connect(m_prevBtn, &QToolButton::clicked, this, [this] { stepMonth(-1); });
    connect(m_nextBtn, &QToolButton::clicked, this, [this] { stepMonth(1); });
}

void AntenatalCareWidget::resetForm() {
    for (auto it = m_fields.begin(); it != m_fields.end(); ++it) {
        const QString& key = it.key();
        QWidget* widget = it.value();
        if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
            edit->clear();
        } else if (auto* combo = qobject_cast<QComboBox*>(widget)) {
            const QString defaultData = combo->property("defaultData").toString();
            const int index = combo->findData(defaultData);
            combo->setCurrentIndex(index >= 0 ? index : 0);
        } else if (auto* spin = qobject_cast<QSpinBox*>(widget)) {
            spin->setValue(0);
        } else if (auto* dateEdit = qobject_cast<QDateEdit*>(widget);
                   dateEdit != nullptr && key == "date_recorded") {
            const QDate today = QDate::currentDate();
            const bool inSelectedMonth = today.year() == m_year && today.month() == m_month;
            dateEdit->setDate(inSelectedMonth ? today : QDate(m_year, m_month, 1));
        }
    }
    updateRecordDateRange();
}

void AntenatalCareWidget::updateRecordDateRange() {
    if (m_recordDateEdit == nullptr) {
        return;
    }
    const QDate start(m_year, m_month, 1);
    const QDate end(m_year, m_month, start.daysInMonth());
    m_recordDateEdit->setDateRange(start, end);
    if (m_recordDateEdit->date() < start || m_recordDateEdit->date() > end) {
        const QDate today = QDate::currentDate();
        m_recordDateEdit->setDate(today >= start && today <= end ? today : start);
    }
}

QString AntenatalCareWidget::fieldValue(const QString& key) const {
    QWidget* widget = m_fields.value(key);
    if (const auto* edit = qobject_cast<const QLineEdit*>(widget)) {
        return edit->text().trimmed();
    }
    if (const auto* combo = qobject_cast<const QComboBox*>(widget)) {
        return combo->currentData().toString();
    }
    if (const auto* spin = qobject_cast<const QSpinBox*>(widget)) {
        return QString::number(spin->value());
    }
    if (const auto* dateEdit = qobject_cast<const QDateEdit*>(widget)) {
        return dateEdit->date().toString(Qt::ISODate);
    }
    return {};
}

AntenatalVisit AntenatalCareWidget::collectVisit() const {
    AntenatalVisit visit;
    visit.dateRecorded = fieldValue("date_recorded");
    visit.serialNo = fieldValue("serial_no");
    visit.clientNo = fieldValue("client_no");
    visit.age = fieldValue("age").toInt();
    visit.ancVisit = fieldValue("anc_visit");
    visit.referralStatus = fieldValue("referral_status");
    visit.iptDose = fieldValue("ipt_dose");
    visit.iron = fieldValue("iron");
    visit.folicAcid = fieldValue("folic_acid");
    visit.freeLlin = fieldValue("free_llin");
    visit.syphilis = fieldValue("syphilis");
    visit.pmtctCode = fieldValue("pmtct_code");
    visit.art = fieldValue("art");
    return visit;
}

void AntenatalCareWidget::onMonthChanged(const QDate& date) {
    m_year = date.year();
    m_month = date.month();
    updateRecordDateRange();
    refreshReport();
}

void AntenatalCareWidget::stepMonth(int months) {
    const QDate current = m_monthEdit->date();
    const QDate next = QDate(current.year(), current.month(), 1).addMonths(months);
    m_monthEdit->setDate(next);
}

void AntenatalCareWidget::saveRecord() {
    const AntenatalVisit visit = collectVisit();
    QString missing;
    if (visit.serialNo.isEmpty()) {
        missing = "Serial No";
    } else if (visit.clientNo.isEmpty()) {
        missing = "Client No / ANC No";
    } else if (visit.age <= 0) {
        missing = "Age";
    }

    if (!missing.isEmpty()) {
        QMessageBox::warning(this, "Antenatal Record", missing + " is required.");
        return;
    }

    if (!m_db.saveAntenatalVisit(visit)) {
        QMessageBox::critical(this, "Antenatal Record",
                              "Unable to save the antenatal record.\n" + m_db.getLastError());
        return;
    }

    resetForm();
    refreshReport();
    QMessageBox::information(this, "Antenatal Record", "Antenatal record saved successfully.");
}

void AntenatalCareWidget::refreshReport() {
    const AntenatalData records = m_db.fetchAntenatalVisits(m_year, m_month);
    m_report = buildAntenatalReport(records, m_year, m_month);
    m_view->setHtml(antenatalReportHtml(m_report));
}

void AntenatalCareWidget::exportReport() {
    if (m_report.year <= 0 || m_report.month <= 0) {
        QMessageBox::warning(this, "Export Report", "No report data is available to export.");
        return;
    }

    const QString monthName =
        QLocale(QLocale::English).monthName(m_report.month, QLocale::LongFormat);
    const QString defaultName =
        QString("Antenatal_Report_%1_%2.docx").arg(monthName).arg(m_report.year);
    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsDir.isEmpty()) {
        documentsDir = QDir::homePath();
    }

    QString filePath = QFileDialog::getSaveFileName(this, "Export Antenatal Report",
                                                    QDir(documentsDir).filePath(defaultName),
                                                    "Word Documents (*.docx)");
    if (filePath.isEmpty()) {
        return;
    }
    if (!filePath.endsWith(".docx", Qt::CaseInsensitive)) {
        filePath += ".docx";
    }

    QString error;
    if (!exportAntenatalReportToDocx(filePath, m_report, &error)) {
        QMessageBox::critical(this, "Export Error", "Unable to export the report:\n" + error);
        return;
    }
    QMessageBox::information(this, "Export Complete", "Antenatal report exported to:\n" + filePath);
}
