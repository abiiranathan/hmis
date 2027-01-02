#include "mchcare.hpp"

#include <QAbstractSpinBox>
#include <QDate>
#include <QDateEdit>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTextBrowser>
#include <QToolButton>
#include <QVBoxLayout>

#include <utility>

#include "database.hpp"
#include "docxexport.hpp"

namespace {

QSpinBox* makeSpinBox(QWidget* parent, int maxValue = 9999) {
    auto* spin = new QSpinBox(parent);
    spin->setRange(0, maxValue);
    spin->setButtonSymbols(QAbstractSpinBox::NoButtons);
    spin->setAlignment(Qt::AlignCenter);
    spin->setMinimumWidth(48);
    return spin;
}

QLabel* makeValueLabel(QWidget* parent) {
    auto* label = new QLabel(QStringLiteral("0"), parent);
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet("font-weight: bold;");
    return label;
}

QWidget* makeScrollTab(QTabWidget* tabs, const QString& title) {
    auto* scroll = new QScrollArea(tabs);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::StyledPanel);

    auto* container = new QWidget(scroll);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(8);

    scroll->setWidget(container);
    tabs->addTab(scroll, title);
    return container;
}

QPlainTextEdit* addTextArea(QVBoxLayout* layout, QWidget* parent, const QString& title,
                            const QString& placeholder, int height = 72) {
    auto* group = new QGroupBox(title, parent);
    auto* groupLayout = new QVBoxLayout(group);
    auto* edit = new QPlainTextEdit(group);
    edit->setPlaceholderText(placeholder);
    edit->setTabChangesFocus(true);
    edit->setMinimumHeight(height);
    groupLayout->addWidget(edit);
    layout->addWidget(group);
    return edit;
}

QGridLayout* makeAgeGrid(QGroupBox* group, const QStringList& labels,
                         QHash<QString, QSpinBox*>& spins, const QString& keyPrefix,
                         QLabel*& totalLabel, QWidget* parent) {
    auto* grid = new QGridLayout(group);
    grid->setHorizontalSpacing(4);
    grid->setVerticalSpacing(4);

    auto* header = new QLabel(QStringLiteral("AGE GROUP"), group);
    header->setStyleSheet("font-weight: bold;");
    grid->addWidget(header, 0, 0);
    for (int i = 0; i < labels.size(); ++i) {
        auto* label = new QLabel(labels.at(i), group);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet("font-weight: bold;");
        grid->addWidget(label, 0, i + 1);
    }
    auto* totalHeader = new QLabel(QStringLiteral("TOTAL"), group);
    totalHeader->setAlignment(Qt::AlignCenter);
    totalHeader->setStyleSheet("font-weight: bold;");
    grid->addWidget(totalHeader, 0, static_cast<int>(labels.size()) + 1);

    for (int i = 0; i < labels.size(); ++i) {
        auto* spin = makeSpinBox(parent);
        grid->addWidget(spin, 1, i + 1);
        spins.insert(QStringLiteral("%1.%2").arg(keyPrefix).arg(i), spin);
    }
    totalLabel = makeValueLabel(parent);
    grid->addWidget(totalLabel, 1, static_cast<int>(labels.size()) + 1);
    return grid;
}

}  // namespace

MchCareWidget::MchCareWidget(Database& db, QWidget* parent) : QWidget(parent), m_db(db) {
    const QDate today = QDate::currentDate();
    m_year = today.year();
    m_month = today.month();

    buildUi();
    connectSignals();
    loadRecord();
}

void MchCareWidget::buildUi() {
    auto* rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(8, 8, 8, 8);
    rootLayout->setSpacing(6);

    auto* toolbar = new QHBoxLayout();
    auto* titleLabel = new QLabel("MCH Report", this);
    titleLabel->setStyleSheet("font-weight: bold; font-size: 12pt; color: #115e59;");
    toolbar->addWidget(titleLabel);
    toolbar->addSpacing(12);
    toolbar->addWidget(new QLabel("MCH report month:", this));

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

    m_saveBtn = new QPushButton("Save MCH Report", this);
    m_saveBtn->setObjectName("primaryButton");
    m_saveBtn->setDefault(true);
    m_exportBtn = new QPushButton("Export to DOCX", this);
    toolbar->addWidget(m_saveBtn);
    toolbar->addWidget(m_exportBtn);
    rootLayout->addLayout(toolbar);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);

    m_formTabs = new QTabWidget(splitter);
    QWidget* fpTab = makeScrollTab(m_formTabs, "FP, ANC && Maternity");
    QWidget* yccTab = makeScrollTab(m_formTabs, "YCC Attendance");
    QWidget* immunizationTab = makeScrollTab(m_formTabs, "Immunization");
    QWidget* screeningTab = makeScrollTab(m_formTabs, "Screening && Narrative");

    buildFamilyPlanningTab(fpTab);
    buildYccAttendanceTab(yccTab);
    buildImmunizationTab(immunizationTab);
    buildScreeningTab(screeningTab);

    m_view = new QTextBrowser(splitter);
    m_view->setOpenExternalLinks(false);

    splitter->addWidget(m_formTabs);
    splitter->addWidget(m_view);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({820, 620});
    rootLayout->addWidget(splitter, 1);
}

void MchCareWidget::buildFamilyPlanningTab(QWidget* container) {
    auto* layout = static_cast<QVBoxLayout*>(container->layout());

    auto* introEdit =
        addTextArea(layout, container, QStringLiteral("Report introduction"),
                    QStringLiteral("Leave blank to use the standard introduction."), 56);
    m_texts.insert("narr.intro", introEdit);

    const auto addFormSpin = [&](QFormLayout* form, QWidget* parent, const QString& label,
                                 const QString& key, int maxValue = 9999) {
        auto* spin = makeSpinBox(parent, maxValue);
        form->addRow(label, spin);
        m_spins.insert(key, spin);
        return spin;
    };

    auto* fpGroup = new QGroupBox("Family Planning Unit", container);
    auto* fpForm = new QFormLayout(fpGroup);
    fpForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    addFormSpin(fpForm, fpGroup, "Emergency contraceptives", "fp.emergency");
    addFormSpin(fpForm, fpGroup, "Combined Oral Contraceptives (COCs)", "fp.coc");
    addFormSpin(fpForm, fpGroup, "3 months injections", "fp.injections");
    addFormSpin(fpForm, fpGroup, "3 year implant (Implanon)", "fp.implanon");
    addFormSpin(fpForm, fpGroup, "5 year implant (Jadella)", "fp.jadella");
    addFormSpin(fpForm, fpGroup, "Women on IUDs", "fp.iuds");
    addFormSpin(fpForm, fpGroup, "IUD removals", "fp.iud_removals");
    addFormSpin(fpForm, fpGroup, "Implant removals (Jadella)", "fp.implant_removals");
    m_fpTotalLabel = makeValueLabel(fpGroup);
    fpForm->addRow("TOTAL NUMBER OF CLIENTS SERVED", m_fpTotalLabel);
    layout->addWidget(fpGroup);

    auto* fpAgeGroup = new QGroupBox("Family planning clients by age", container);
    QLabel* fpAgeTotal = nullptr;
    makeAgeGrid(fpAgeGroup, mchAgeGroupLabels(), m_spins, "fp.age", fpAgeTotal, fpAgeGroup);
    m_labels.insert("fp.age.total", fpAgeTotal);
    layout->addWidget(fpAgeGroup);

    auto* fpNarrative = addTextArea(
        layout, container, QStringLiteral("Family planning narrative"),
        QStringLiteral("Leave blank to generate the narrative from the family planning total."),
        64);
    m_texts.insert("narr.fp", fpNarrative);

    auto* ancGroup =
        new QGroupBox("Antenatal Care (extracted from Antenatal Care register)", container);
    auto* ancLayout = new QVBoxLayout(ancGroup);
    auto* ancForm = new QFormLayout();
    const auto addDerived = [&](const QString& label, const QString& key) {
        auto* value = makeValueLabel(ancGroup);
        ancForm->addRow(label, value);
        m_labels.insert(key, value);
    };
    addDerived("1st ANC Visit", "anc.first");
    addDerived("2nd ANC Visit", "anc.second");
    addDerived("3rd ANC Visit", "anc.third");
    addDerived("4th ANC Visit", "anc.fourth");
    addDerived("5th ANC Visit and above", "anc.fifth");
    addDerived("TOTAL NUMBER OF CLIENTS SERVED", "anc.total");
    ancLayout->addLayout(ancForm);

    auto* ancAgeGroup = new QGroupBox("Antenatal mothers by age", ancGroup);
    auto* ancAgeGrid = new QGridLayout(ancAgeGroup);
    const QStringList ageLabels = mchAgeGroupLabels();
    for (int i = 0; i < ageLabels.size(); ++i) {
        auto* label = new QLabel(ageLabels.at(i), ancAgeGroup);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet("font-weight: bold;");
        ancAgeGrid->addWidget(label, 0, i);
        auto* value = makeValueLabel(ancAgeGroup);
        ancAgeGrid->addWidget(value, 1, i);
        m_labels.insert(QStringLiteral("anc.age.%1").arg(i), value);
    }
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): Qt owns the layout via ancAgeGroup.
    ancLayout->addWidget(ancAgeGroup);
    auto* note = new QLabel(
        "These figures update automatically from records saved in the Antenatal Care tab for the "
        "selected month.",
        ancGroup);
    note->setWordWrap(true);
    note->setStyleSheet("color: #64748b; font-size: 8pt;");
    ancLayout->addWidget(note);
    layout->addWidget(ancGroup);

    auto* ancNarrative = addTextArea(
        layout, container, QStringLiteral("Antenatal care narrative"),
        QStringLiteral("Leave blank to generate the narrative from the ANC total."), 64);
    m_texts.insert("narr.anc", ancNarrative);

    auto* maternityGroup = new QGroupBox("Maternity and Deliveries", container);
    auto* maternityForm = new QFormLayout(maternityGroup);
    maternityForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    addFormSpin(maternityForm, maternityGroup, "Clients admitted", "mat.admitted");
    addFormSpin(maternityForm, maternityGroup, "Mothers referred", "mat.referred");
    addFormSpin(maternityForm, maternityGroup, "Mothers referred for C-Section",
                "mat.referred_csection");
    addFormSpin(maternityForm, maternityGroup, "Mothers referred for complications/emergencies",
                "mat.referred_complications");
    addFormSpin(maternityForm, maternityGroup, "Infants referred for particular services",
                "mat.infants_referred");
    addFormSpin(maternityForm, maternityGroup, "Mothers returning for post-natal care",
                "mat.postnatal_returns");
    layout->addWidget(maternityGroup);

    auto* deliveredAgeGroup = new QGroupBox("Mothers who delivered by age", container);
    QLabel* deliveredAgeTotal = nullptr;
    makeAgeGrid(deliveredAgeGroup, mchAgeGroupLabels(), m_spins, "mat.age", deliveredAgeTotal,
                deliveredAgeGroup);
    m_labels.insert("mat.age.total", deliveredAgeTotal);
    layout->addWidget(deliveredAgeGroup);

    auto* maternitySummary = addTextArea(
        layout, container, QStringLiteral("Maternity summary"),
        QStringLiteral("Leave blank to generate the summary from the maternity counts."), 64);
    m_texts.insert("mat.summary", maternitySummary);

    auto* maternityCases = addTextArea(
        layout, container, QStringLiteral("Detailed maternity cases"),
        QStringLiteral("Detailed client information. Enter one paragraph per line."), 120);
    m_texts.insert("mat.cases", maternityCases);
}

void MchCareWidget::buildYccAttendanceTab(QWidget* container) {
    auto* layout = static_cast<QVBoxLayout*>(container->layout());

    auto* group = new QGroupBox("Young Child Clinic (YCC) Attendance", container);
    auto* grid = new QGridLayout(group);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(4);

    const QStringList headers = {"AGE RANGE", "MALE", "FEMALE", "TOTAL"};
    for (int col = 0; col < headers.size(); ++col) {
        auto* label = new QLabel(headers.at(col), group);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet("font-weight: bold;");
        grid->addWidget(label, 0, col);
    }

    const QStringList ageLabels = mchYccAgeGroupLabels();
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        grid->addWidget(new QLabel(ageLabels.at(age), group), age + 1, 0);

        auto* male = makeSpinBox(group);
        auto* female = makeSpinBox(group);
        grid->addWidget(male, age + 1, 1);
        grid->addWidget(female, age + 1, 2);
        m_spins.insert(QStringLiteral("ycc.att.%1.male").arg(age), male);
        m_spins.insert(QStringLiteral("ycc.att.%1.female").arg(age), female);

        auto* total = makeValueLabel(group);
        grid->addWidget(total, age + 1, 3);
        m_yccAttendanceRowTotals[static_cast<std::size_t>(age)] = total;
    }

    auto* totalLabel = new QLabel("TOTAL ATTENDANCE", group);
    totalLabel->setStyleSheet("font-weight: bold;");
    grid->addWidget(totalLabel, kYccAgeGroupCount + 1, 0, 1, 3, Qt::AlignRight);
    m_yccAttendanceGrandTotalLabel = makeValueLabel(group);
    grid->addWidget(m_yccAttendanceGrandTotalLabel, kYccAgeGroupCount + 1, 3);
    layout->addWidget(group);

    auto* narrative = addTextArea(
        layout, container, QStringLiteral("YCC narrative"),
        QStringLiteral("Leave blank to generate the narrative from the YCC attendance total."), 72);
    m_texts.insert("narr.ycc", narrative);
    layout->addStretch();
}

void MchCareWidget::buildImmunizationTab(QWidget* container) {
    auto* layout = static_cast<QVBoxLayout*>(container->layout());

    const QString headerStyle =
        "QLabel { border: 1px solid #94a3b8; border-radius: 6px; background-color: #e2e8f0; "
        "padding: 4px; font-weight: bold; }";
    const QString ageStyle =
        "QLabel { border: 1px solid #94a3b8; border-radius: 6px; background-color: #f8fafc; "
        "padding: 4px 6px; }";
    const QString spinStyle =
        "QSpinBox { border: 1px solid #94a3b8; border-radius: 6px; padding: 4px 6px; "
        "background-color: #ffffff; min-height: 24px; }"
        "QSpinBox:hover { border: 1px solid #0f766e; }"
        "QSpinBox:focus { border: 2px solid #0f766e; }";
    const QString totalStyle =
        "QLabel { border: 1px solid #94a3b8; border-radius: 6px; background-color: #f0fdfa; "
        "padding: 4px; font-weight: bold; }";

    auto* card = new QFrame(container);
    card->setObjectName("immunizationCard");
    card->setStyleSheet(
        "#immunizationCard { background-color: #f8fafc; border: 1px solid #cbd5e1; "
        "border-radius: 8px; }");
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(10, 8, 10, 10);
    cardLayout->setSpacing(6);

    auto* title = new QLabel("Immunization", card);
    title->setStyleSheet(
        "font-weight: bold; color: #115e59; font-size: 10pt; border: none; background: "
        "transparent;");
    cardLayout->addWidget(title);

    auto* gridHost = new QWidget(card);
    gridHost->setStyleSheet("background: transparent; border: none;");
    auto* grid = new QGridLayout(gridHost);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(3);
    grid->setVerticalSpacing(3);
    cardLayout->addWidget(gridHost);

    auto* ageHeader = new QLabel("AGE RANGE", gridHost);
    ageHeader->setAlignment(Qt::AlignCenter);
    ageHeader->setStyleSheet(headerStyle + "font-size: 8pt;");
    grid->addWidget(ageHeader, 0, 0, 2, 1);

    const QStringList antigenLabels = mchImmunizationAntigenLabels();
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        auto* label = new QLabel(antigenLabels.at(antigen), gridHost);
        label->setAlignment(Qt::AlignCenter);
        label->setWordWrap(true);
        label->setStyleSheet(headerStyle + "font-size: 7pt;");
        const int col = 1 + (antigen * 2);
        grid->addWidget(label, 0, col, 1, 2);

        auto* maleHeader = new QLabel("M", gridHost);
        maleHeader->setAlignment(Qt::AlignCenter);
        maleHeader->setStyleSheet(headerStyle + "font-size: 8pt;");
        auto* femaleHeader = new QLabel("F", gridHost);
        femaleHeader->setAlignment(Qt::AlignCenter);
        femaleHeader->setStyleSheet(headerStyle + "font-size: 8pt;");
        grid->addWidget(maleHeader, 1, col);
        grid->addWidget(femaleHeader, 1, col + 1);
    }

    auto* totalHeader = new QLabel("TOTAL", gridHost);
    totalHeader->setAlignment(Qt::AlignCenter);
    totalHeader->setStyleSheet(headerStyle + "font-size: 8pt;");
    grid->addWidget(totalHeader, 0, 1 + (kMchAntigenCount * 2), 2, 1);

    const QStringList ageLabels = mchYccAgeGroupLabels();
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        const int row = 2 + age;
        auto* ageLabel = new QLabel(ageLabels.at(age), gridHost);
        ageLabel->setMinimumWidth(105);
        ageLabel->setStyleSheet(ageStyle + "font-size: 8pt;");
        grid->addWidget(ageLabel, row, 0);

        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            const int col = 1 + (antigen * 2);
            auto* male = makeSpinBox(gridHost, 999);
            auto* female = makeSpinBox(gridHost, 999);
            male->setMinimumWidth(42);
            female->setMinimumWidth(42);
            male->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            female->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            male->setStyleSheet(spinStyle);
            female->setStyleSheet(spinStyle);
            grid->addWidget(male, row, col);
            grid->addWidget(female, row, col + 1);
            m_spins.insert(QStringLiteral("ycc.imm.%1.%2.male").arg(age).arg(antigen), male);
            m_spins.insert(QStringLiteral("ycc.imm.%1.%2.female").arg(age).arg(antigen), female);
        }

        auto* total = makeValueLabel(gridHost);
        total->setMinimumWidth(42);
        total->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        total->setStyleSheet(totalStyle);
        grid->addWidget(total, row, 1 + (kMchAntigenCount * 2));
        m_immunizationRowTotals[static_cast<std::size_t>(age)] = total;
    }

    const int totalRow = 2 + kYccAgeGroupCount;
    auto* totalRowLabel = new QLabel("TOTAL", gridHost);
    totalRowLabel->setMinimumWidth(105);
    totalRowLabel->setStyleSheet(totalStyle + "font-size: 8pt;");
    grid->addWidget(totalRowLabel, totalRow, 0);
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        const int col = 1 + (antigen * 2);
        auto* maleTotal = makeValueLabel(gridHost);
        auto* femaleTotal = makeValueLabel(gridHost);
        maleTotal->setMinimumWidth(42);
        femaleTotal->setMinimumWidth(42);
        maleTotal->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        femaleTotal->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        maleTotal->setStyleSheet(totalStyle);
        femaleTotal->setStyleSheet(totalStyle);
        grid->addWidget(maleTotal, totalRow, col);
        grid->addWidget(femaleTotal, totalRow, col + 1);
        m_immunizationColumnMaleTotals[static_cast<std::size_t>(antigen)] = maleTotal;
        m_immunizationColumnFemaleTotals[static_cast<std::size_t>(antigen)] = femaleTotal;
    }
    m_immunizationGrandTotalLabel = makeValueLabel(gridHost);
    m_immunizationGrandTotalLabel->setMinimumWidth(42);
    m_immunizationGrandTotalLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_immunizationGrandTotalLabel->setStyleSheet(totalStyle);
    grid->addWidget(m_immunizationGrandTotalLabel, totalRow, 1 + (kMchAntigenCount * 2));

    grid->setColumnStretch(0, 0);
    for (int col = 1; col <= kMchAntigenCount * 2; ++col) {
        grid->setColumnStretch(col, 1);
    }
    grid->setColumnStretch(1 + (kMchAntigenCount * 2), 0);

    layout->addWidget(card);
    layout->addStretch();
}

void MchCareWidget::buildScreeningTab(QWidget* container) {
    auto* layout = static_cast<QVBoxLayout*>(container->layout());

    auto* group = new QGroupBox("Screening", container);
    auto* grid = new QGridLayout(group);
    grid->setHorizontalSpacing(8);
    grid->setVerticalSpacing(4);

    const QStringList headers = {"SERVICE", "STATIC", "OUTREACH", "TESTED POSITIVE (AT BOTH)"};
    for (int col = 0; col < headers.size(); ++col) {
        auto* label = new QLabel(headers.at(col), group);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet("font-weight: bold;");
        grid->addWidget(label, 0, col);
    }

    struct ScreeningRowDefinition {
        QString label;
        QString key;
    };
    const QList<ScreeningRowDefinition> rows = {
        {.label = QStringLiteral("No. of expectant mothers screened for Malaria"),
         .key = "malaria"},
        {.label = QStringLiteral("No. of expectant mothers screened for U.T.I"), .key = "uti"},
        {.label = QStringLiteral("No. of expectant mothers screened for H.I.V"), .key = "hiv"},
        {.label = QStringLiteral("No. of expectant mothers screened for Anaemia"),
         .key = "anaemia"},
        {.label = QStringLiteral("No. of HIV Positive newborns in the reporting period"),
         .key = "newborn"},
    };

    for (int row = 0; row < rows.size(); ++row) {
        auto* label = new QLabel(rows.at(row).label, group);
        label->setWordWrap(true);
        grid->addWidget(label, row + 1, 0);

        const QStringList columns = {"static", "outreach", "positive"};
        for (int col = 0; col < columns.size(); ++col) {
            auto* spin = makeSpinBox(group);
            grid->addWidget(spin, row + 1, col + 1);
            m_spins.insert(QStringLiteral("screen.%1.%2").arg(rows.at(row).key, columns.at(col)),
                           spin);
        }
    }
    layout->addWidget(group);

    auto* homeVisit =
        addTextArea(layout, container, QStringLiteral("Home visit"),
                    QStringLiteral("Enter the home visit narrative for the month."), 100);
    m_texts.insert("narr.home", homeVisit);

    auto* closing =
        addTextArea(layout, container, QStringLiteral("Special thanks / closing remarks"),
                    QStringLiteral("Enter closing remarks. One paragraph per line."), 130);
    m_texts.insert("narr.closing", closing);
    layout->addStretch();
}

void MchCareWidget::connectSignals() {
    connect(m_monthEdit, &QDateEdit::dateChanged, this, &MchCareWidget::onMonthChanged);
    connect(m_prevBtn, &QToolButton::clicked, this, [this] { stepMonth(-1); });
    connect(m_nextBtn, &QToolButton::clicked, this, [this] { stepMonth(1); });
    connect(m_saveBtn, &QPushButton::clicked, this, &MchCareWidget::saveRecord);
    connect(m_exportBtn, &QPushButton::clicked, this, &MchCareWidget::exportReport);

    for (QSpinBox const* spin : std::as_const(m_spins)) {
        connect(spin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int) {
            updateDerivedLabels();
            refreshPreview();
        });
    }
    for (QPlainTextEdit const* edit : std::as_const(m_texts)) {
        connect(edit, &QPlainTextEdit::textChanged, this, [this] { refreshPreview(); });
    }
}

int MchCareWidget::spinValue(const QString& key) const {
    const QSpinBox* spin = m_spins.value(key);
    return spin != nullptr ? spin->value() : 0;
}

void MchCareWidget::setSpinValue(const QString& key, int value) {
    QSpinBox* spin = m_spins.value(key);
    if (spin == nullptr) {
        return;
    }
    const QSignalBlocker blocker(spin);
    spin->setValue(value);
}

QString MchCareWidget::textValue(const QString& key) const {
    const QPlainTextEdit* edit = m_texts.value(key);
    return edit != nullptr ? edit->toPlainText() : QString();
}

void MchCareWidget::setTextValue(const QString& key, const QString& value) {
    QPlainTextEdit* edit = m_texts.value(key);
    if (edit == nullptr) {
        return;
    }
    const QSignalBlocker blocker(edit);
    edit->setPlainText(value);
}

void MchCareWidget::onMonthChanged(const QDate& date) {
    m_year = date.year();
    m_month = date.month();
    loadRecord();
}

void MchCareWidget::stepMonth(int months) {
    const QDate current = m_monthEdit->date();
    const QDate next = QDate(current.year(), current.month(), 1).addMonths(months);
    m_monthEdit->setDate(next);
}

void MchCareWidget::loadRecord() {
    MchReportData report;
    if (const auto saved = m_db.fetchMchReport(m_year, m_month)) {
        report = *saved;
    }
    report.year = m_year;
    report.month = m_month;
    m_ancRecords = m_db.fetchAntenatalVisits(m_year, m_month);
    populateReport(report);
    updateDerivedLabels();
    refreshPreview();
}

void MchCareWidget::populateReport(const MchReportData& report) {
    const MchFamilyPlanning& fp = report.familyPlanning;
    setSpinValue("fp.emergency", fp.emergencyContraceptives);
    setSpinValue("fp.coc", fp.combinedOral);
    setSpinValue("fp.injections", fp.injections3Month);
    setSpinValue("fp.implanon", fp.implants3Year);
    setSpinValue("fp.jadella", fp.implants5Year);
    setSpinValue("fp.iuds", fp.iuds);
    setSpinValue("fp.iud_removals", fp.iudRemovals);
    setSpinValue("fp.implant_removals", fp.implantRemovals);
    for (int i = 0; i < kMchAgeGroupCount; ++i) {
        setSpinValue(QStringLiteral("fp.age.%1").arg(i),
                     fp.clientsByAge[static_cast<std::size_t>(i)]);
    }

    const MchMaternity& mat = report.maternity;
    setSpinValue("mat.admitted", mat.admitted);
    setSpinValue("mat.referred", mat.referred);
    setSpinValue("mat.referred_csection", mat.referredCsection);
    setSpinValue("mat.referred_complications", mat.referredComplications);
    setSpinValue("mat.infants_referred", mat.infantsReferred);
    setSpinValue("mat.postnatal_returns", mat.postnatalReturns);
    for (int i = 0; i < kMchAgeGroupCount; ++i) {
        setSpinValue(QStringLiteral("mat.age.%1").arg(i),
                     mat.deliveredByAge[static_cast<std::size_t>(i)]);
    }

    const auto setScreening = [&](const QString& key, const MchScreeningRow& row) {
        setSpinValue(QStringLiteral("screen.%1.static").arg(key), row.stat);
        setSpinValue(QStringLiteral("screen.%1.outreach").arg(key), row.outreach);
        setSpinValue(QStringLiteral("screen.%1.positive").arg(key), row.positive);
    };
    setScreening("malaria", report.screening.malaria);
    setScreening("uti", report.screening.uti);
    setScreening("hiv", report.screening.hiv);
    setScreening("anaemia", report.screening.anaemia);
    setScreening("newborn", report.screening.hivPositiveNewborns);

    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        const MchSexCount& attendance = report.yccAttendance[static_cast<std::size_t>(age)];
        setSpinValue(QStringLiteral("ycc.att.%1.male").arg(age), attendance.male);
        setSpinValue(QStringLiteral("ycc.att.%1.female").arg(age), attendance.female);

        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            const MchSexCount& count =
                report
                    .immunization[static_cast<std::size_t>(age)][static_cast<std::size_t>(antigen)];
            setSpinValue(QStringLiteral("ycc.imm.%1.%2.male").arg(age).arg(antigen), count.male);
            setSpinValue(QStringLiteral("ycc.imm.%1.%2.female").arg(age).arg(antigen),
                         count.female);
        }
    }

    setTextValue("narr.intro", report.narratives.intro);
    setTextValue("narr.fp", report.narratives.familyPlanning);
    setTextValue("narr.anc", report.narratives.antenatal);
    setTextValue("narr.ycc", report.narratives.ycc);
    setTextValue("narr.home", report.narratives.homeVisit);
    setTextValue("narr.closing", report.narratives.closingRemarks);
    setTextValue("mat.summary", mat.summary);
    setTextValue("mat.cases", mat.cases);
}

MchReportData MchCareWidget::collectReport() const {
    MchReportData report;
    report.year = m_year;
    report.month = m_month;

    MchFamilyPlanning& fp = report.familyPlanning;
    fp.emergencyContraceptives = spinValue("fp.emergency");
    fp.combinedOral = spinValue("fp.coc");
    fp.injections3Month = spinValue("fp.injections");
    fp.implants3Year = spinValue("fp.implanon");
    fp.implants5Year = spinValue("fp.jadella");
    fp.iuds = spinValue("fp.iuds");
    fp.iudRemovals = spinValue("fp.iud_removals");
    fp.implantRemovals = spinValue("fp.implant_removals");
    for (int i = 0; i < kMchAgeGroupCount; ++i) {
        fp.clientsByAge[static_cast<std::size_t>(i)] =
            spinValue(QStringLiteral("fp.age.%1").arg(i));
    }

    MchMaternity& mat = report.maternity;
    mat.admitted = spinValue("mat.admitted");
    mat.referred = spinValue("mat.referred");
    mat.referredCsection = spinValue("mat.referred_csection");
    mat.referredComplications = spinValue("mat.referred_complications");
    mat.infantsReferred = spinValue("mat.infants_referred");
    mat.postnatalReturns = spinValue("mat.postnatal_returns");
    for (int i = 0; i < kMchAgeGroupCount; ++i) {
        mat.deliveredByAge[static_cast<std::size_t>(i)] =
            spinValue(QStringLiteral("mat.age.%1").arg(i));
    }
    mat.summary = textValue("mat.summary");
    mat.cases = textValue("mat.cases");

    const auto readScreening = [&](const QString& key) {
        return MchScreeningRow{
            .stat = spinValue(QStringLiteral("screen.%1.static").arg(key)),
            .outreach = spinValue(QStringLiteral("screen.%1.outreach").arg(key)),
            .positive = spinValue(QStringLiteral("screen.%1.positive").arg(key)),
        };
    };
    report.screening.malaria = readScreening("malaria");
    report.screening.uti = readScreening("uti");
    report.screening.hiv = readScreening("hiv");
    report.screening.anaemia = readScreening("anaemia");
    report.screening.hivPositiveNewborns = readScreening("newborn");

    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        report.yccAttendance[static_cast<std::size_t>(age)] = {
            .male = spinValue(QStringLiteral("ycc.att.%1.male").arg(age)),
            .female = spinValue(QStringLiteral("ycc.att.%1.female").arg(age)),
        };
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            report
                .immunization[static_cast<std::size_t>(age)][static_cast<std::size_t>(antigen)] = {
                .male = spinValue(QStringLiteral("ycc.imm.%1.%2.male").arg(age).arg(antigen)),
                .female = spinValue(QStringLiteral("ycc.imm.%1.%2.female").arg(age).arg(antigen)),
            };
        }
    }

    report.narratives.intro = textValue("narr.intro");
    report.narratives.familyPlanning = textValue("narr.fp");
    report.narratives.antenatal = textValue("narr.anc");
    report.narratives.ycc = textValue("narr.ycc");
    report.narratives.homeVisit = textValue("narr.home");
    report.narratives.closingRemarks = textValue("narr.closing");
    return report;
}

void MchCareWidget::updateDerivedLabels() {
    const int fpTotal = spinValue("fp.emergency") + spinValue("fp.coc") +
                        spinValue("fp.injections") + spinValue("fp.implanon") +
                        spinValue("fp.jadella") + spinValue("fp.iuds");
    if (m_fpTotalLabel != nullptr) {
        m_fpTotalLabel->setText(QString::number(fpTotal));
    }

    const auto sumAgeKeys = [&](const QString& prefix) {
        int total = 0;
        for (int i = 0; i < kMchAgeGroupCount; ++i) {
            total += spinValue(QStringLiteral("%1.%2").arg(prefix).arg(i));
        }
        return total;
    };
    if (auto* label = m_labels.value("fp.age.total")) {
        label->setText(QString::number(sumAgeKeys("fp.age")));
    }
    if (auto* label = m_labels.value("mat.age.total")) {
        label->setText(QString::number(sumAgeKeys("mat.age")));
    }

    int yccGrandTotal = 0;
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        const int rowTotal = spinValue(QStringLiteral("ycc.att.%1.male").arg(age)) +
                             spinValue(QStringLiteral("ycc.att.%1.female").arg(age));
        yccGrandTotal += rowTotal;
        if (QLabel* label = m_yccAttendanceRowTotals[static_cast<std::size_t>(age)]) {
            label->setText(QString::number(rowTotal));
        }
    }
    if (m_yccAttendanceGrandTotalLabel != nullptr) {
        m_yccAttendanceGrandTotalLabel->setText(QString::number(yccGrandTotal));
    }

    std::array<int, kMchAntigenCount> columnMale{};
    std::array<int, kMchAntigenCount> columnFemale{};
    int immunizationGrandTotal = 0;
    for (int age = 0; age < kYccAgeGroupCount; ++age) {
        int rowTotal = 0;
        for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
            const int male = spinValue(QStringLiteral("ycc.imm.%1.%2.male").arg(age).arg(antigen));
            const int female =
                spinValue(QStringLiteral("ycc.imm.%1.%2.female").arg(age).arg(antigen));
            columnMale[static_cast<std::size_t>(antigen)] += male;
            columnFemale[static_cast<std::size_t>(antigen)] += female;
            rowTotal += male + female;
        }
        immunizationGrandTotal += rowTotal;
        if (QLabel* label = m_immunizationRowTotals[static_cast<std::size_t>(age)]) {
            label->setText(QString::number(rowTotal));
        }
    }
    for (int antigen = 0; antigen < kMchAntigenCount; ++antigen) {
        if (QLabel* label = m_immunizationColumnMaleTotals[static_cast<std::size_t>(antigen)]) {
            label->setText(QString::number(columnMale[static_cast<std::size_t>(antigen)]));
        }
        if (QLabel* label = m_immunizationColumnFemaleTotals[static_cast<std::size_t>(antigen)]) {
            label->setText(QString::number(columnFemale[static_cast<std::size_t>(antigen)]));
        }
    }
    if (m_immunizationGrandTotalLabel != nullptr) {
        m_immunizationGrandTotalLabel->setText(QString::number(immunizationGrandTotal));
    }
}

void MchCareWidget::updateAncLabels(const MchAncSummary& anc) {
    const auto set = [&](const QString& key, int value) {
        if (QLabel* label = m_labels.value(key)) {
            label->setText(QString::number(value));
        }
    };

    set("anc.first", anc.firstVisit);
    set("anc.second", anc.secondVisit);
    set("anc.third", anc.thirdVisit);
    set("anc.fourth", anc.fourthVisit);
    set("anc.fifth", anc.fifthPlusVisit);
    set("anc.total", anc.total);
    for (int i = 0; i < kMchAgeGroupCount; ++i) {
        set(QStringLiteral("anc.age.%1").arg(i), anc.mothersByAge[static_cast<std::size_t>(i)]);
    }
}

void MchCareWidget::refreshPreview() {
    m_report = buildMchReport(collectReport(), m_ancRecords);
    updateAncLabels(m_report.anc);
    m_view->setHtml(mchReportHtml(m_report));
}

void MchCareWidget::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    if (m_year > 0 && m_month > 0 && m_view != nullptr) {
        m_ancRecords = m_db.fetchAntenatalVisits(m_year, m_month);
        refreshPreview();
    }
}

void MchCareWidget::saveRecord() {
    const MchReportData report = collectReport();
    if (!m_db.saveMchReport(report)) {
        QMessageBox::critical(this, "MCH Report",
                              "Unable to save the MCH report.\n" + m_db.getLastError());
        return;
    }
    m_ancRecords = m_db.fetchAntenatalVisits(m_year, m_month);
    refreshPreview();
    QMessageBox::information(this, "MCH Report", "MCH report saved successfully.");
}

void MchCareWidget::exportReport() {
    if (m_year <= 0 || m_month < 1 || m_month > 12) {
        QMessageBox::warning(this, "Export Report", "No report data is available to export.");
        return;
    }

    m_ancRecords = m_db.fetchAntenatalVisits(m_year, m_month);
    const MchReportData report = buildMchReport(collectReport(), m_ancRecords);

    const QString monthName = QLocale(QLocale::English).monthName(m_month, QLocale::LongFormat);
    const QString defaultName = QString("MCH_Report_%1_%2.docx").arg(monthName).arg(m_year);
    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsDir.isEmpty()) {
        documentsDir = QDir::homePath();
    }

    QString filePath = QFileDialog::getSaveFileName(this, "Export MCH Report",
                                                    QDir(documentsDir).filePath(defaultName),
                                                    "Word Documents (*.docx)");
    if (filePath.isEmpty()) {
        return;
    }
    if (!filePath.endsWith(".docx", Qt::CaseInsensitive)) {
        filePath += ".docx";
    }

    QString error;
    if (!exportMchReportToDocx(filePath, report, &error)) {
        QMessageBox::critical(this, "Export Error", "Unable to export the report:\n" + error);
        return;
    }
    QMessageBox::information(this, "Export Complete", "MCH report exported to:\n" + filePath);
}
