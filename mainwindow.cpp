
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSplitter>
#include <QTabWidget>
#include <QVBoxLayout>
#include <array>

#include "./ui_mainwindow.h"

#include "antenatalcare.hpp"
#include "consultationreport.hpp"
#include "mainwindow.hpp"
#include "mchcare.hpp"
#include "periodreports.hpp"
#include "register.hpp"
#include "registerentrydialog.hpp"
#include "registerimportdialog.hpp"

MainWindow::MainWindow(Database& conn, QWidget* parent)
    : QMainWindow(parent), ui(new Ui::MainWindow), db(conn) {
    ui->setupUi(this);
    setWindowIcon(QIcon(":/favicon.ico"));
    setWindowTitle("HMIS 105");
    menuBar()->hide();

    // Compact status bar.
    ui->statusbar->setFixedHeight(18);
    QFont statusFont = ui->statusbar->font();
    statusFont.setPointSize(8);
    ui->statusbar->setFont(statusFont);
    ui->statusbar->setStyleSheet(
        "QStatusBar { padding: 0px; margin: 0px; } QStatusBar::item { border: none; }");
    ui->statusbar->setSizeGripEnabled(false);

    // Make the sidebar resizable and collapsible via a draggable splitter.
    ui->sidebar->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    ui->sidebar->setMinimumWidth(220);
    ui->sidebar->setMaximumWidth(QWIDGETSIZE_MAX);
    ui->verticalLayout->setContentsMargins(6, 6, 6, 6);
    ui->verticalLayout->setSpacing(4);

    auto* rightPanel = new QWidget(ui->frame);
    auto* rightLayout = new QVBoxLayout(rightPanel);
    rightLayout->setContentsMargins(6, 0, 0, 0);
    rightLayout->setSpacing(4);

    const auto moveWidget = [&](QWidget* widget, int stretch = 0) {
        ui->gridLayout_2->removeWidget(widget);
        rightLayout->addWidget(widget, stretch);
    };

    ui->gridLayout_2->removeWidget(ui->sidebar);
    moveWidget(ui->label_2);
    moveWidget(ui->tableAttendances);
    moveWidget(ui->labelReferrals);
    moveWidget(ui->tableReferrals);
    ui->gridLayout_2->removeItem(ui->horizontalLayout_3);
    rightLayout->addLayout(ui->horizontalLayout_3);
    moveWidget(ui->tableDiagnoses, 1);

    auto* sidebarSplitter = new QSplitter(Qt::Horizontal, ui->frame);
    sidebarSplitter->setObjectName("sidebarSplitter");
    sidebarSplitter->setChildrenCollapsible(true);
    sidebarSplitter->setHandleWidth(6);
    sidebarSplitter->setToolTip("Drag to resize or collapse the sidebar");
    sidebarSplitter->addWidget(ui->sidebar);
    sidebarSplitter->addWidget(rightPanel);
    sidebarSplitter->setCollapsible(0, true);
    sidebarSplitter->setCollapsible(1, false);
    sidebarSplitter->setStretchFactor(0, 0);
    sidebarSplitter->setStretchFactor(1, 1);
    sidebarSplitter->setSizes({340, 900});
    ui->gridLayout_2->addWidget(sidebarSplitter, 0, 0);

    // Redesign the main window as two tabs: HMIS 105 report and Consultation report.
    auto* tabs = new QTabWidget(this);
    ui->gridLayout->removeWidget(ui->frame);
    auto* hmisTab = new QWidget(tabs);
    auto* hmisLayout = new QVBoxLayout(hmisTab);
    hmisLayout->setContentsMargins(0, 0, 0, 0);
    hmisLayout->addWidget(ui->frame);
    tabs->addTab(hmisTab, "HMIS 105 Report");

    consultationReport = new ConsultationReportWidget(db, tabs);
    ui->verticalLayout->removeWidget(ui->referralFrame);
    consultationReport->setReferralWidget(ui->referralFrame);
    tabs->addTab(consultationReport, "Consultation Report");

    biAnnualReport = new PeriodReportWidget(db, PeriodReportWidget::Mode::Biannual, tabs);
    tabs->addTab(biAnnualReport, "Bi-Annual Report");

    annualReport = new PeriodReportWidget(db, PeriodReportWidget::Mode::Annual, tabs);
    tabs->addTab(annualReport, "Annual Report");

    auto* antenatalCare = new AntenatalCareWidget(db, tabs);
    tabs->addTab(antenatalCare, "Antenatal Care");

    auto* mchCare = new MchCareWidget(db, tabs);
    tabs->addTab(mchCare, "MCH Report");
    setCentralWidget(tabs);

    connect(tabs, &QTabWidget::currentChanged, this,
            [this](int /*index*/) { refreshVisibleReport(); });

    // Setup signals and slots
    connectSignals();

    // Build the UI
    initUI();

    // Set current date as last month
    // This will trigger data to be fetched
    const QDate date = QDate::currentDate();
    ui->dateEdit->setDate(date);
    ui->dateEdit->setMaximumDate(QDate::currentDate());
    updateMonthNavigation();
}

// Destructor
MainWindow::~MainWindow() { delete ui; }

// Read default diagnosis names from resource file
namespace {

QStringList readDefaultDiagnoses(QWidget* parent) {
    QFile file(":/diagnoses.txt");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(parent, "Error", "Unable to open diagnoses file");
        return {};
    }

    QStringList diagnoses;
    while (!file.atEnd()) {
        const QByteArray line = file.readLine();
        const QString str = QString::fromUtf8(line).trimmed();
        if (!str.isEmpty()) {
            diagnoses << str;
        }
    }
    return diagnoses;
}

QStringList officialRegisterDiagnoses(const QStringList& bundledDiagnoses) {
    QStringList official;
    for (const QString& diagnosis : bundledDiagnoses) {
        // Internal/non-standard diagnoses are appended after the register entries.
        if (diagnosis.compare("Alcohol use", Qt::CaseInsensitive) == 0) {
            break;
        }
        official << diagnosis;
    }
    return official;
}

QList<Diagnosis> orderDiagnosesForDisplay(const QList<Diagnosis>& stored,
                                          const QStringList& standardNames) {
    QHash<QString, Diagnosis> storedByKey;
    for (const Diagnosis& diagnosis : stored) {
        storedByKey.insert(diagnosis.name.simplified().toCaseFolded(), diagnosis);
    }

    QSet<QString> includedKeys;
    QList<Diagnosis> ordered;
    for (const QString& standardName : standardNames) {
        const QString key = standardName.simplified().toCaseFolded();
        const auto it = storedByKey.constFind(key);
        if (it == storedByKey.constEnd() || includedKeys.contains(key)) {
            continue;
        }
        ordered << it.value();
        includedKeys.insert(key);
    }
    for (const Diagnosis& diagnosis : stored) {
        const QString key = diagnosis.name.simplified().toCaseFolded();
        if (!includedKeys.contains(key)) {
            ordered << diagnosis;
            includedKeys.insert(key);
        }
    }
    return ordered;
}

}  // namespace

void MainWindow::initUI() {
    const QStringList defaultDiagnoses = readDefaultDiagnoses(this);
    if (defaultDiagnoses.isEmpty()) {
        QMessageBox::critical(this, "Error", "No default diagnoses found");
        qApp->exit(1);
        return;
    }
    bundledDiagnosisNames = defaultDiagnoses;
    standardDiagnosisNames = officialRegisterDiagnoses(defaultDiagnoses);
    standardDiagnosisKeys.clear();
    for (const QString& diagnosis : standardDiagnosisNames) {
        standardDiagnosisKeys.insert(diagnosis.simplified().toCaseFolded());
    }

    // Keep existing databases up to date with diagnoses added to the bundled register file.
    if (!db.insertMissingDiagnoses(defaultDiagnoses)) {
        QMessageBox::critical(this, "Error", "Unable to sync default diagnoses");
        qApp->exit(1);
        return;
    }

    // Populate all diagnoses
    auto storedDiagnoses = db.getAllDiagnoses();
    if (!storedDiagnoses) {
        QMessageBox::critical(this, "Error", "Unable to fetch diagnoses from the database");
        qApp->exit(1);
        return;
    }
    if (storedDiagnoses.value().isEmpty()) {
        QMessageBox::critical(this, "Error", "No diagnoses found in the database");
        qApp->exit(1);
        return;
    }

    // Display bundled diagnoses in the order defined by diagnoses.txt, followed by any
    // user-added diagnoses that only exist in the database.
    diagnoses = orderDiagnosesForDisplay(storedDiagnoses.value(), bundledDiagnosisNames);

    // Populate the list widget with all diagnoses
    ui->listWidgetAllDiagnoses->clear();

    diagnosisNames.clear();

    // Populate the list widget with all diagnoses
    for (const Diagnosis& d : diagnoses) {
        diagnosisNames << d.name;
    }

    ui->listWidgetAllDiagnoses->addItems(diagnosisNames);

    // Initialize stats maps
    SexMap sexMap;
    sexMap.insert(MALE, 0);
    sexMap.insert(FEMALE, 0);

    // Initialize ageCategory map
    AgeCategoryMap ageCategoryMap;
    ageCategoryMap.insert(ZERO_TO_TWENTY_EIGHT_DAYS, sexMap);
    ageCategoryMap.insert(TWENTY_NINE_DAYS_TO_FOUR_YEARS, sexMap);
    ageCategoryMap.insert(FIVE_TO_NINE_YEARS, sexMap);
    ageCategoryMap.insert(TEN_TO_NINETEEN_YEARS, sexMap);
    ageCategoryMap.insert(TWENTY_YEARS_AND_ABOVE, sexMap);

    // New attendance -> YES, Re-attendance -> NO
    attendanceStats.insert(YES, ageCategoryMap);
    attendanceStats.insert(NO, ageCategoryMap);

    // Initialize all diagnoses to zero counts
    for (const QString& diagnosis : diagnosisNames) {
        diagnosisStats.insert(diagnosis, ageCategoryMap);
    }

    initializeTableWidget(ui->tableAttendances, 2);
    ui->tableAttendances->setStyleSheet("QHeaderView::section { font-size: 12px; }");
    ui->tableAttendances->verticalHeader()->setDefaultSectionSize(22);
    ui->tableAttendances->setMaximumHeight(74);

    initializeTableWidget(ui->tableReferrals, 0);
    ui->tableReferrals->setStyleSheet("QHeaderView::section { font-size: 12px; }");
    ui->tableReferrals->verticalHeader()->setDefaultSectionSize(22);
    ui->tableReferrals->setMaximumHeight(72);

    initializeTableWidget(ui->tableDiagnoses, static_cast<int>(diagnosisNames.size()));
    ui->tableDiagnoses->setStyleSheet(
        "QTableWidget::item { padding: 0px 2px; } "
        "QHeaderView::section { font-size: 14px; padding: 0px 2px; }");

    QFont diagnosisFont = ui->tableDiagnoses->font();
    diagnosisFont.setPointSize(13);
    ui->tableDiagnoses->setFont(diagnosisFont);
    ui->tableDiagnoses->verticalHeader()->setDefaultSectionSize(20);
    ui->tableDiagnoses->verticalHeader()->setMinimumSectionSize(18);

    QHeaderView* horizontal_header = ui->tableDiagnoses->horizontalHeader();
    horizontal_header->setStyleSheet("QHeaderView::section { font-size: 11px; padding: 0px 2px; }");

    // create vetical header labels for attendances
    const QStringList vHeaders = {"NEW ATTENDANCE", "RE-ATTENDANCE"};
    ui->tableAttendances->setVerticalHeaderLabels(vHeaders);

    // Set vertical headers for all diagnoses
    ui->tableDiagnoses->setVerticalHeaderLabels(diagnosisNames);

    // Set current defaults
    ui->comboBoxCategory->setCurrentText(TWENTY_YEARS_AND_ABOVE);
    ui->comboBoxNewAttendance->setCurrentText(YES);
    ui->comboBoxReferralCategory->setCurrentText(TWENTY_YEARS_AND_ABOVE);
    ui->comboBoxReferralSex->setCurrentText(FEMALE);

    // Form labels in the sidebar need to be more compact than the default.
    QFont sidebarLabelFont = font();
    sidebarLabelFont.setPointSize(8);
    const QList<QLabel*> sidebarLabels = ui->sidebar->findChildren<QLabel*>();
    for (QLabel* label : sidebarLabels) {
        label->setFont(sidebarLabelFont);
    }
}

void MainWindow::connectSignals() {
    connect(ui->listWidgetAllDiagnoses, &QListWidget::itemDoubleClicked, this,
            &MainWindow::addToSelectedDiagnoses);

    connect(ui->listWidgetSelected, &QListWidget::itemDoubleClicked, this,
            &MainWindow::removeFromSelectedDiagnoses);

    // When you type to filter diagnoses, update list widget
    connect(ui->lineEdit, &QLineEdit::textChanged, this, &MainWindow::diagnosisQueryChanged);

    connect(ui->dateEdit, &QDateEdit::dateChanged, this, &MainWindow::onDateChanged);
    connect(ui->btnPrevMonth, &QPushButton::clicked, this, &MainWindow::onPreviousMonth);
    connect(ui->btnNextMonth, &QPushButton::clicked, this, &MainWindow::onNextMonth);

    // Connect form buttons
    connect(ui->btnSave, &QPushButton::clicked, this, &MainWindow::onSave);
    connect(ui->btnReset, &QPushButton::clicked, this, &MainWindow::onResetForm);
    connect(ui->btnSaveReferral, &QPushButton::clicked, this, &MainWindow::onSaveReferral);

    // Connect menu actions
    connect(ui->actionExit, &QAction::triggered, qApp, &QCoreApplication::quit);

    connect(ui->actionView_Register, &QAction::triggered, this, &MainWindow::onViewRegister);
    connect(ui->actionImport_Register_OCR, &QAction::triggered, this,
            &MainWindow::onImportRegisterOcr);
    connect(ui->actionRegister_Entry, &QAction::triggered, this, &MainWindow::onRegisterEntry);

    // Hide empty diagnoses if checked
    connect(ui->checkHideEmpty, &QCheckBox::checkStateChanged, this,
            &MainWindow::toggleHideEmptyHiagnoses);

    connect(ui->checkExcludeNonStandard, &QCheckBox::checkStateChanged, this,
            &MainWindow::toggleExcludeNonStandardDiagnoses);

    // Search diagnosis table by name
    connect(ui->txtFilter, &QLineEdit::textChanged, this, &MainWindow::filterVisibleDiagnoses);

    // actionViewall diagnoses
    connect(ui->actionView_All_Diagnoses, &QAction::triggered, this, &MainWindow::onViewDiagnoses);
    connect(ui->actionRegister_New_Diagnosis, &QAction::triggered, this,
            &MainWindow::onAddDiagnosis);
}

bool MainWindow::isStandardDiagnosis(const QString& name) const {
    return standardDiagnosisKeys.contains(name.simplified().toCaseFolded());
}

void MainWindow::filterDiagnoses(const QString& query) {
    const QString trimmedQuery = query.trimmed();
    const bool excludeNonStandard = ui->checkExcludeNonStandard->isChecked();

    matchingDiagnoses = {};
    for (const QString& d : diagnosisNames) {
        if (excludeNonStandard && !isStandardDiagnosis(d)) {
            continue;
        }
        if (trimmedQuery.isEmpty() || d.contains(trimmedQuery, Qt::CaseInsensitive)) {
            matchingDiagnoses.append(d);
        }
    }

    ui->listWidgetAllDiagnoses->clear();
    ui->listWidgetAllDiagnoses->addItems(matchingDiagnoses);
}

void MainWindow::applyDiagnosisTableFilters() {
    const QString query = ui->txtFilter->text().trimmed();
    const bool hideEmpty = ui->checkHideEmpty->isChecked();
    const bool excludeNonStandard = ui->checkExcludeNonStandard->isChecked();
    const int rowCount = ui->tableDiagnoses->rowCount();
    const int columnCount = ui->tableDiagnoses->columnCount();
    const QAbstractItemModel* model = ui->tableDiagnoses->model();

    for (int row = 0; row < rowCount; ++row) {
        const QTableWidgetItem* headerItem = ui->tableDiagnoses->verticalHeaderItem(row);
        const QString name = headerItem != nullptr ? headerItem->text().trimmed() : QString();
        const bool matchesSearch = query.isEmpty() || name.contains(query, Qt::CaseInsensitive);
        const bool excludedStandard = excludeNonStandard && !isStandardDiagnosis(name);

        bool isRowEmpty = true;
        if (hideEmpty && matchesSearch) {
            for (int col = 0; col < columnCount; ++col) {
                const QModelIndex index = model->index(row, col);
                if (model->data(index).toInt() != 0) {
                    isRowEmpty = false;
                    break;
                }
            }
        }

        const bool hidden = !matchesSearch || excludedStandard || (hideEmpty && isRowEmpty);
        ui->tableDiagnoses->setRowHidden(row, hidden);
    }
}

void MainWindow::toggleHideEmptyHiagnoses(Qt::CheckState /*state*/) {
    applyDiagnosisTableFilters();
}

void MainWindow::toggleExcludeNonStandardDiagnoses(Qt::CheckState /*state*/) {
    filterDiagnoses(ui->lineEdit->text());
    applyDiagnosisTableFilters();
}

void MainWindow::onResetForm() {
    if (ui->noClearForm->isChecked()) {
        return;
    }

    // Reset the form
    if (!ui->checkKeepDiagnoses->isChecked()) {
        ui->listWidgetSelected->clear();
    }

    ui->comboBoxCategory->setCurrentText(TWENTY_YEARS_AND_ABOVE);
    ui->comboBoxNewAttendance->setCurrentText(YES);
    ui->comboBoxSex->setCurrentText(FEMALE);
}

void MainWindow::onSave() {
    QString ageCategory;
    QString newAttendance;
    QString sex;
    QString ipNumber;
    QDate selectedDate;

    QStringList diagnosisList;

    ageCategory = ui->comboBoxCategory->currentText();
    newAttendance = ui->comboBoxNewAttendance->currentText();
    sex = ui->comboBoxSex->currentText();
    selectedDate = ui->dateEdit->date();
    ipNumber = ui->IPN->text();

    for (int i = 0; i < ui->listWidgetSelected->count(); ++i) {
        diagnosisList << ui->listWidgetSelected->item(i)->text();
    }

    // Fields must in declaration order in C++, unlike in C
    const NewHMISData data = {
        .ageCategory = ageCategory,
        .sex = sex,
        .newAttendance = newAttendance,
        .diagnoses = diagnosisList,
        .ipNumber = ipNumber,
        .month = selectedDate.month(),
        .year = selectedDate.year(),
    };

    if (db.saveNewRow(data)) {
        // Reset form
        onResetForm();

        // Refresh the attendances tableWidget
        populateAttendances(selectedDate.year(), selectedDate.month());

        // Refresh the diagnoses tableWidget
        populateDiagnoses(selectedDate.year(), selectedDate.month());
        refreshReports();

        // Show status message
        statusBar()->showMessage("Record inserted successfully", 5000);

        // Increment IP Number automatically
        if (!ipNumber.isEmpty()) {
            bool ok;
            int ipNumberInt = ipNumber.toInt(&ok);
            if (ok) {
                ipNumberInt++;  // Increment
                // Format with leading zeros
                ipNumber = QString("%1").arg(ipNumberInt, 3, 10, QChar('0'));
                ui->IPN->setText(ipNumber);  // Set the new IP Number
            }
        }
    } else {
        QMessageBox::critical(this, "Insert Error", "Unable to insert row into the database");
    }
}

void MainWindow::initializeTableWidget(QTableWidget* w, int rowCount) {
    w->setColumnCount(static_cast<int>(diagnosisTableHeaders.size()));
    w->setHorizontalHeaderLabels(diagnosisTableHeaders);

    QHeaderView* horizontalHeader = w->horizontalHeader();
    for (int col = 0; col < w->columnCount(); ++col) {
        horizontalHeader->setSectionResizeMode(col, QHeaderView::Stretch);
    }

    horizontalHeader->setStyleSheet("font-family: Arial; font-size: 12px;");

    w->setEditTriggers(QAbstractItemView::NoEditTriggers);  // Disable cell editing
    w->setAlternatingRowColors(true);
    w->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    w->setRowCount(rowCount);
}

void MainWindow::populateAttendances(int year, int month) {
    const HMISData rows = db.fetchHMISData(year, month);

    // Copy initial attendance stats map
    auto map = attendanceStats;

    // Update counts per category and sex
    for (const HMISRow& row : rows) {
        map[row.newAttendance][hmis105AgeCategory(row.ageCategory)][row.sex]++;
    }

    // Attendances table has only two rows
    for (int row = 0; row < 2; row++) {
        const QString newAttendance = row == 0 ? YES : NO;

        setAttendenceTableItem(row, 0, map[newAttendance][ZERO_TO_TWENTY_EIGHT_DAYS][MALE]);
        setAttendenceTableItem(row, 1, map[newAttendance][ZERO_TO_TWENTY_EIGHT_DAYS][FEMALE]);

        setAttendenceTableItem(row, 2, map[newAttendance][TWENTY_NINE_DAYS_TO_FOUR_YEARS][MALE]);
        setAttendenceTableItem(row, 3, map[newAttendance][TWENTY_NINE_DAYS_TO_FOUR_YEARS][FEMALE]);

        setAttendenceTableItem(row, 4, map[newAttendance][FIVE_TO_NINE_YEARS][MALE]);
        setAttendenceTableItem(row, 5, map[newAttendance][FIVE_TO_NINE_YEARS][FEMALE]);

        setAttendenceTableItem(row, 6, map[newAttendance][TEN_TO_NINETEEN_YEARS][MALE]);
        setAttendenceTableItem(row, 7, map[newAttendance][TEN_TO_NINETEEN_YEARS][FEMALE]);

        setAttendenceTableItem(row, 8, map[newAttendance][TWENTY_YEARS_AND_ABOVE][MALE]);
        setAttendenceTableItem(row, 9, map[newAttendance][TWENTY_YEARS_AND_ABOVE][FEMALE]);
    }
}

void MainWindow::setAttendenceTableItem(int row, int column, int number) {
    ui->tableAttendances->setItem(row, column, new QTableWidgetItem(QString::number(number)));

    // If number is > 0, make bold
    if (number > 0) {
        QTableWidgetItem* item = ui->tableAttendances->item(row, column);
        if (item != nullptr) {
            item->setFont(QFont("Arial", 12, QFont::Bold));
        }
    }
}

void MainWindow::setDiagnosisTableItem(int row, int column, int number) {
    QTableWidgetItem* item = ui->tableDiagnoses->item(row, column);
    if (item == nullptr) {
        item = new QTableWidgetItem();
        ui->tableDiagnoses->setItem(row, column, item);
    }
    item->setText(QString::number(number));
    QFont cellFont("Arial", 11);
    cellFont.setBold(number > 0);
    item->setFont(cellFont);
}

void MainWindow::populateDiagnoses(int year, int month) {
    const HMISData rows = db.fetchHMISData(year, month);

    // Copy initial attendance stats map
    auto map = diagnosisStats;

    QHash<QString, QString> displayNameByKey;
    for (const QString& diagnosis : diagnosisNames) {
        displayNameByKey.insert(diagnosis.simplified().toCaseFolded(), diagnosis);
    }

    QHash<QString, QStringList> mappedDiagnosesCache;
    for (const HMISRow& row : rows) {
        const QString ageCategory = hmis105AgeCategory(row.ageCategory);
        for (const QString& rawDiagnosis : row.diagnoses) {
            const QString dx = rawDiagnosis.trimmed();
            if (dx.isEmpty() || dx.compare("None", Qt::CaseInsensitive) == 0) {
                continue;
            }
            auto cacheIt = mappedDiagnosesCache.find(dx);
            if (cacheIt == mappedDiagnosesCache.end()) {
                QStringList mapped =
                    DiagnosisClassifier::hmisDiagnosisRowsFor(dx, standardDiagnosisNames);
                for (QString& label : mapped) {
                    const auto displayIt =
                        displayNameByKey.constFind(label.simplified().toCaseFolded());
                    if (displayIt != displayNameByKey.constEnd()) {
                        label = displayIt.value();
                    }
                }
                cacheIt = mappedDiagnosesCache.insert(dx, mapped);
            }
            for (const QString& mapped : cacheIt.value()) {
                // This will insert missing diagnoses as per std::unordered_map.
                map[mapped][ageCategory][row.sex]++;
            }
        }
    }

    // Derive the malaria cascade per age group and sex:
    // tested = suspected + confirmed, confirmed treated = confirmed,
    // total treated = tested (assume all cases are treated).
    const QStringList ageCategories = {ZERO_TO_TWENTY_EIGHT_DAYS, TWENTY_NINE_DAYS_TO_FOUR_YEARS,
                                       FIVE_TO_NINE_YEARS, TEN_TO_NINETEEN_YEARS,
                                       TWENTY_YEARS_AND_ABOVE};
    const QString suspectedMalaria = QStringLiteral("Suspected Malaria (fever)");
    const QString testedMalaria = QStringLiteral("Malaria Tested (B/S & RDT)");
    const QString confirmedMalaria = QStringLiteral("Malaria confirmed (B/S & RDT)");
    const QString confirmedMalariaTreated = QStringLiteral("Confirmed Malaria cases treated");
    const QString totalMalariaTreated = QStringLiteral("Total malaria cases treated");
    for (const QString& ageCategory : ageCategories) {
        for (const Sex& sex : {MALE, FEMALE}) {
            const int suspected = map[suspectedMalaria][ageCategory][sex];
            const int confirmed = map[confirmedMalaria][ageCategory][sex];
            const int tested = suspected + confirmed;
            map[testedMalaria][ageCategory][sex] = tested;
            map[confirmedMalariaTreated][ageCategory][sex] = confirmed;
            map[totalMalariaTreated][ageCategory][sex] = tested;
        }
    }

    // Add stanadard diagnoses
    ui->tableDiagnoses->setUpdatesEnabled(false);
    for (int row = 0; row < diagnosisNames.size(); row++) {
        const QString dx = diagnosisNames[row];
        if (!map.contains(dx)) {
            continue;
        }

        setDiagnosisTableItem(row, 0, map[dx][ZERO_TO_TWENTY_EIGHT_DAYS][MALE]);
        setDiagnosisTableItem(row, 1, map[dx][ZERO_TO_TWENTY_EIGHT_DAYS][FEMALE]);

        setDiagnosisTableItem(row, 2, map[dx][TWENTY_NINE_DAYS_TO_FOUR_YEARS][MALE]);
        setDiagnosisTableItem(row, 3, map[dx][TWENTY_NINE_DAYS_TO_FOUR_YEARS][FEMALE]);

        setDiagnosisTableItem(row, 4, map[dx][FIVE_TO_NINE_YEARS][MALE]);
        setDiagnosisTableItem(row, 5, map[dx][FIVE_TO_NINE_YEARS][FEMALE]);

        setDiagnosisTableItem(row, 6, map[dx][TEN_TO_NINETEEN_YEARS][MALE]);
        setDiagnosisTableItem(row, 7, map[dx][TEN_TO_NINETEEN_YEARS][FEMALE]);

        setDiagnosisTableItem(row, 8, map[dx][TWENTY_YEARS_AND_ABOVE][MALE]);
        setDiagnosisTableItem(row, 9, map[dx][TWENTY_YEARS_AND_ABOVE][FEMALE]);
    }
    ui->tableDiagnoses->setUpdatesEnabled(true);

    applyDiagnosisTableFilters();
}

void MainWindow::onSaveReferral() {
    const QString referredTo = ui->lineEditReferredTo->text().trimmed();
    if (referredTo.isEmpty()) {
        QMessageBox::warning(this, "Referral", "Please enter where the patient is referred to.");
        return;
    }

    const QDate selectedDate = ui->dateEdit->date();
    const NewReferralData data = {
        .ageCategory = ui->comboBoxReferralCategory->currentText(),
        .sex = ui->comboBoxReferralSex->currentText(),
        .referredTo = referredTo,
        .month = selectedDate.month(),
        .year = selectedDate.year(),
    };

    if (db.saveNewReferral(data)) {
        ui->lineEditReferredTo->clear();
        populateReferrals(selectedDate.year(), selectedDate.month());
        refreshReports();
        statusBar()->showMessage("Referral saved successfully", 3000);
    } else {
        QMessageBox::critical(this, "Insert Error", "Unable to save referral");
    }
}

namespace {

int hmisAgeCategoryIndex(const QString& category) {
    const QString normalized = hmis105AgeCategory(category);
    if (normalized == "0 - 28 days") {
        return 0;
    }
    if (normalized == "29 days - 4 years") {
        return 1;
    }
    if (normalized == "5 - 9 years") {
        return 2;
    }
    if (normalized == "10 - 19 years") {
        return 3;
    }
    if (normalized == "20 years and above") {
        return 4;
    }
    return -1;
}

}  // namespace

void MainWindow::populateReferrals(int year, int month) {
    const ReferralData referrals = db.fetchReferrals(year, month);
    std::array<int, 10> totals{};
    for (const ReferralRow& referral : referrals) {
        const int ageIndex = hmisAgeCategoryIndex(referral.ageCategory);
        if (ageIndex < 0) {
            continue;
        }
        int sexIndex = -1;
        if (referral.sex.compare("Male", Qt::CaseInsensitive) == 0) {
            sexIndex = 0;
        } else if (referral.sex.compare("Female", Qt::CaseInsensitive) == 0) {
            sexIndex = 1;
        }
        if (sexIndex < 0) {
            continue;
        }
        const auto column =
            (static_cast<std::size_t>(ageIndex) * 2) + static_cast<std::size_t>(sexIndex);
        totals[column]++;
    }

    ui->tableReferrals->clearContents();
    ui->tableReferrals->setRowCount(1);
    for (int col = 0; col < 10; ++col) {
        const int value = totals[static_cast<std::size_t>(col)];
        auto* item = new QTableWidgetItem(QString::number(value));
        if (value > 0) {
            item->setFont(QFont("Arial", 12, QFont::Bold));
        }
        ui->tableReferrals->setItem(0, col, item);
    }
    ui->tableReferrals->setVerticalHeaderLabels({QStringLiteral("Referrals from unit")});
}

void MainWindow::refreshReports() {
    consultationReportDirty = true;
    biAnnualReportDirty = true;
    annualReportDirty = true;
    refreshVisibleReport();
}

void MainWindow::refreshVisibleReport() {
    if (consultationReport != nullptr && consultationReport->isVisible() &&
        consultationReportDirty) {
        consultationReport->setPeriod(currentYear, currentMonth);
        consultationReportDirty = false;
    }
    if (biAnnualReport != nullptr && biAnnualReport->isVisible() && biAnnualReportDirty) {
        biAnnualReport->setPeriod(currentYear, currentMonth);
        biAnnualReportDirty = false;
    }
    if (annualReport != nullptr && annualReport->isVisible() && annualReportDirty) {
        annualReport->setPeriod(currentYear, currentMonth);
        annualReportDirty = false;
    }
}

void MainWindow::addToSelectedDiagnoses(QListWidgetItem* item) {
    QStringList selectedItems;
    for (int i = 0; i < ui->listWidgetSelected->count(); ++i) {
        selectedItems << ui->listWidgetSelected->item(i)->text();
    }

    const int row = static_cast<int>(selectedItems.size());
    if (selectedItems.contains(item->text())) {
        QMessageBox::information(this, "Duplicate diagnosis", item->text() + " already added!");
        return;
    }
    ui->listWidgetSelected->insertItem(row, item->text());
}

void MainWindow::removeFromSelectedDiagnoses(QListWidgetItem* item) {
    delete ui->listWidgetSelected->takeItem(ui->listWidgetSelected->row(item));
}

void MainWindow::updateMonthNavigation() {
    const QDate current = QDate::currentDate();
    const QDate selected = ui->dateEdit->date();
    const bool atCurrentMonth =
        selected.year() == current.year() && selected.month() == current.month();
    const bool beyondCurrentMonth =
        selected.year() > current.year() ||
        (selected.year() == current.year() && selected.month() > current.month());
    ui->btnNextMonth->setEnabled(!atCurrentMonth && !beyondCurrentMonth);
}

void MainWindow::onPreviousMonth() {
    const QDate selected = ui->dateEdit->date();
    const QDate previous = QDate(selected.year(), selected.month(), 1).addMonths(-1);
    ui->dateEdit->setDate(previous);
}

void MainWindow::onNextMonth() {
    const QDate selected = ui->dateEdit->date();
    const QDate next = QDate(selected.year(), selected.month(), 1).addMonths(1);
    const QDate current = QDate::currentDate();
    if (next.year() > current.year() ||
        (next.year() == current.year() && next.month() > current.month())) {
        return;
    }
    ui->dateEdit->setDate(next);
}

void MainWindow::onDateChanged(const QDate& date) {
    currentYear = date.year();
    currentMonth = date.month();
    populateAttendances(currentYear, currentMonth);
    populateDiagnoses(currentYear, currentMonth);
    populateReferrals(currentYear, currentMonth);

    // Set the next IP for the current month
    const QString nextIP = db.nextIPNumber(date.year(), date.month());
    ui->IPN->setText(nextIP);

    refreshReports();
    updateMonthNavigation();
}

void MainWindow::onViewRegister() {
    const QDate date = ui->dateEdit->date();
    const int year = date.year();
    const int month = date.month();

    const HMISData rows = db.fetchHMISData(year, month);

    auto* registerDialog = new Register(&db, year, month, this);

    registerDialog->setData(rows);
    registerDialog->showMaximized();

    // Show plots
    auto dxMap = diagnosisStats;
    auto attendanceMap = attendanceStats;

    for (const HMISRow& row : rows) {
        const QString ageCategory = hmis105AgeCategory(row.ageCategory);
        for (const QString& dx : row.diagnoses) {
            dxMap[dx][ageCategory][row.sex]++;
        }
        attendanceMap[row.newAttendance][ageCategory][row.sex]++;
    }

    registerDialog->plotData(dxMap, attendanceMap);
}

void MainWindow::onRegisterEntry() {
    const QDate date = ui->dateEdit->date();
    const int year = date.year();
    const int month = date.month();
    RegisterEntryDialog dialog(db, standardDiagnosisNames, year, month, this);
    connect(&dialog, &RegisterEntryDialog::rowsSaved, this, [this](int savedYear, int savedMonth) {
        populateAttendances(savedYear, savedMonth);
        populateDiagnoses(savedYear, savedMonth);
        populateReferrals(savedYear, savedMonth);
        refreshReports();
        const QString nextIP = db.nextIPNumber(savedYear, savedMonth);
        if (!nextIP.isEmpty()) {
            ui->IPN->setText(nextIP);
        }
        statusBar()->showMessage("Saved register rows", 5000);
    });
    dialog.exec();
}

void MainWindow::onImportRegisterOcr() {
    const QDate date = ui->dateEdit->date();
    RegisterImportDialog dialog(db, standardDiagnosisNames, date.year(), date.month(), this);
    dialog.exec();
    if (!dialog.savedAnyRows()) {
        return;
    }

    const int year = date.year();
    const int month = date.month();
    populateAttendances(year, month);
    populateDiagnoses(year, month);
    populateReferrals(year, month);
    refreshReports();

    const QString nextIP = db.nextIPNumber(year, month);
    if (!nextIP.isEmpty()) {
        ui->IPN->setText(nextIP);
    }
    statusBar()->showMessage("Imported register rows successfully", 5000);
}

void MainWindow::diagnosisQueryChanged(const QString& query) { filterDiagnoses(query); }

void MainWindow::filterVisibleDiagnoses(const QString& /*query*/) { applyDiagnosisTableFilters(); }

// View all diagnoses in a modal dialog with rename/delete support.
void MainWindow::onViewDiagnoses() {
    const auto storedDiagnoses = db.getAllDiagnoses();
    if (!storedDiagnoses) {
        QMessageBox::critical(this, "Error", "Unable to fetch diagnoses from the database");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle("Diagnoses");
    dialog.setMinimumSize(640, 460);

    auto* layout = new QVBoxLayout(&dialog);
    auto* label = new QLabel(
        "Select a diagnosis to rename or delete. Double-click a row to rename it.", &dialog);
    layout->addWidget(label);

    auto* searchRow = new QHBoxLayout();
    auto* searchEdit = new QLineEdit(&dialog);
    searchEdit->setPlaceholderText("Search diagnoses by name or ID...");
    searchEdit->setClearButtonEnabled(true);
    auto* countLabel = new QLabel(&dialog);
    countLabel->setStyleSheet("color: #64748b;");
    searchRow->addWidget(searchEdit, 1);
    searchRow->addWidget(countLabel);
    layout->addLayout(searchRow);

    auto* table = new QTableWidget(&dialog);
    table->setColumnCount(2);
    table->setHorizontalHeaderLabels({"ID", "DIAGNOSIS"});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table->verticalHeader()->setVisible(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setAlternatingRowColors(true);
    layout->addWidget(table, 1);

    const QList<Diagnosis>& initial = storedDiagnoses.value();
    table->setRowCount(static_cast<int>(initial.size()));
    for (int row = 0; row < initial.size(); ++row) {
        const Diagnosis& diagnosis = initial.at(row);
        auto* idItem = new QTableWidgetItem(QString::number(diagnosis.id));
        idItem->setData(Qt::UserRole, diagnosis.id);
        idItem->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, 0, idItem);
        table->setItem(row, 1, new QTableWidgetItem(diagnosis.name));
    }

    const auto applyFilter = [&] {
        const QString query = searchEdit->text().trimmed();
        int visibleCount = 0;
        for (int row = 0; row < table->rowCount(); ++row) {
            const QTableWidgetItem* idItem = table->item(row, 0);
            const QTableWidgetItem* nameItem = table->item(row, 1);
            const QString id = idItem != nullptr ? idItem->text() : QString();
            const QString name = nameItem != nullptr ? nameItem->text() : QString();
            const bool matches = query.isEmpty() || name.contains(query, Qt::CaseInsensitive) ||
                                 id.contains(query, Qt::CaseInsensitive);
            table->setRowHidden(row, !matches);
            if (matches) {
                ++visibleCount;
            }
        }
        if (table->currentRow() >= 0 && table->isRowHidden(table->currentRow())) {
            table->clearSelection();
            table->setCurrentCell(-1, -1);
        }
        countLabel->setText(QString("%1 of %2").arg(visibleCount).arg(table->rowCount()));
    };
    connect(searchEdit, &QLineEdit::textChanged, &dialog,
            [&](const QString& /*text*/) { applyFilter(); });
    applyFilter();
    searchEdit->setFocus();

    auto* buttonsLayout = new QHBoxLayout();
    auto* renameButton = new QPushButton("Rename", &dialog);
    auto* deleteButton = new QPushButton("Delete", &dialog);
    auto* closeButton = new QPushButton("Close", &dialog);
    closeButton->setDefault(true);
    buttonsLayout->addWidget(renameButton);
    buttonsLayout->addWidget(deleteButton);
    buttonsLayout->addStretch();
    buttonsLayout->addWidget(closeButton);
    layout->addLayout(buttonsLayout);

    bool changed = false;

    const auto renameSelected = [&] {
        const int row = table->currentRow();
        if (row < 0) {
            QMessageBox::warning(&dialog, "Rename Diagnosis", "Select a diagnosis to rename.");
            return;
        }
        QTableWidgetItem const* idItem = table->item(row, 0);
        QTableWidgetItem* nameItem = table->item(row, 1);
        if (idItem == nullptr || nameItem == nullptr) {
            return;
        }
        const int id = idItem->data(Qt::UserRole).toInt();
        const QString oldName = nameItem->text();

        QInputDialog renameDialog(&dialog);
        renameDialog.setWindowTitle("Rename Diagnosis");
        renameDialog.setLabelText("New diagnosis name:");
        renameDialog.setInputMode(QInputDialog::TextInput);
        renameDialog.setTextValue(oldName);
        renameDialog.resize(450, renameDialog.sizeHint().height());
        if (renameDialog.exec() != QDialog::Accepted) {
            return;
        }
        const QString newName = renameDialog.textValue().trimmed();
        if (newName.isEmpty()) {
            QMessageBox::warning(&dialog, "Rename Diagnosis", "Diagnosis name cannot be empty.");
            return;
        }
        if (newName == oldName) {
            return;
        }

        const QString normalized = newName.simplified().toCaseFolded();
        for (int i = 0; i < table->rowCount(); ++i) {
            if (i == row) {
                continue;
            }
            const QTableWidgetItem* other = table->item(i, 1);
            if (other != nullptr && other->text().simplified().toCaseFolded() == normalized) {
                QMessageBox::warning(&dialog, "Rename Diagnosis",
                                     "A diagnosis with that name already exists.");
                return;
            }
        }

        if (!db.renameDiagnosis(id, newName)) {
            QMessageBox::critical(&dialog, "Rename Diagnosis",
                                  "Unable to rename the diagnosis.\n" + db.getLastError());
            return;
        }
        nameItem->setText(newName);
        changed = true;
        applyFilter();
    };

    const auto deleteSelected = [&] {
        const int row = table->currentRow();
        if (row < 0) {
            QMessageBox::warning(&dialog, "Delete Diagnosis", "Select a diagnosis to delete.");
            return;
        }
        QTableWidgetItem const* idItem = table->item(row, 0);
        QTableWidgetItem const* nameItem = table->item(row, 1);
        if (idItem == nullptr || nameItem == nullptr) {
            return;
        }
        const int id = idItem->data(Qt::UserRole).toInt();
        const QString name = nameItem->text();

        const auto reply = QMessageBox::question(
            &dialog, "Delete Diagnosis",
            QString("Delete diagnosis \"%1\"?\n\nIt will also be removed from existing "
                    "patient records.")
                .arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            return;
        }

        if (!db.deleteDiagnosis(id)) {
            QMessageBox::critical(&dialog, "Delete Diagnosis",
                                  "Unable to delete the diagnosis.\n" + db.getLastError());
            return;
        }
        table->removeRow(row);
        changed = true;
        applyFilter();
    };

    connect(renameButton, &QPushButton::clicked, &dialog, renameSelected);
    connect(deleteButton, &QPushButton::clicked, &dialog, deleteSelected);
    connect(table, &QTableWidget::cellDoubleClicked, &dialog,
            [&](int /*row*/, int /*column*/) { renameSelected(); });
    connect(closeButton, &QPushButton::clicked, &dialog, &QDialog::accept);

    dialog.exec();

    if (!changed) {
        return;
    }

    const auto refreshed = db.getAllDiagnoses();
    if (!refreshed) {
        QMessageBox::critical(this, "Error", "Unable to refresh diagnoses from the database");
        return;
    }

    diagnoses = orderDiagnosesForDisplay(refreshed.value(), bundledDiagnosisNames);
    diagnosisNames.clear();
    for (const Diagnosis& diagnosis : diagnoses) {
        diagnosisNames << diagnosis.name;
    }

    filterDiagnoses(ui->lineEdit->text());
    ui->listWidgetSelected->clear();

    SexMap sexMap;
    sexMap.insert(MALE, 0);
    sexMap.insert(FEMALE, 0);

    AgeCategoryMap ageCategoryMap;
    ageCategoryMap.insert(ZERO_TO_TWENTY_EIGHT_DAYS, sexMap);
    ageCategoryMap.insert(TWENTY_NINE_DAYS_TO_FOUR_YEARS, sexMap);
    ageCategoryMap.insert(FIVE_TO_NINE_YEARS, sexMap);
    ageCategoryMap.insert(TEN_TO_NINETEEN_YEARS, sexMap);
    ageCategoryMap.insert(TWENTY_YEARS_AND_ABOVE, sexMap);

    diagnosisStats.clear();
    for (const QString& diagnosis : diagnosisNames) {
        diagnosisStats.insert(diagnosis, ageCategoryMap);
    }

    ui->tableDiagnoses->setRowCount(static_cast<int>(diagnosisNames.size()));
    ui->tableDiagnoses->setVerticalHeaderLabels(diagnosisNames);
    populateDiagnoses(currentYear, currentMonth);
    refreshReports();
}

// Open modal to add new diagnosis
void MainWindow::onAddDiagnosis() {
    QInputDialog dialog(this);
    dialog.setWindowTitle("Add Diagnosis");
    dialog.setLabelText("Enter diagnosis name:");
    dialog.setInputMode(QInputDialog::TextInput);
    dialog.resize(450, dialog.sizeHint().height());
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    const QString name = dialog.textValue().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, "Error", "Diagnosis name cannot be empty");
        return;
    }
    if (db.diagnosisExists(name)) {
        QMessageBox::warning(this, "Error", "Diagnosis already exists");
        return;
    }
    if (db.insertDiagnoses(QStringList{name})) {
        diagnosisNames << name;
        filterDiagnoses(ui->lineEdit->text());
    } else {
        QMessageBox::critical(this, "Error", "Unable to add diagnosis");
    }
}
