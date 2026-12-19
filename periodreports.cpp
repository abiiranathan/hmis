#include "periodreports.hpp"

#include <QDate>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <algorithm>

#include "docxexport.hpp"
#include "reporthtml.hpp"

PeriodReportWidget::PeriodReportWidget(Database& db, Mode mode, QWidget* parent)
    : QWidget(parent), m_db(db), m_mode(mode) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 8);
    layout->setSpacing(6);

    auto* toolbar = new QHBoxLayout();
    m_periodLabel = new QLabel(this);
    m_periodLabel->setStyleSheet("font-weight: bold; color: #1a5fb4;");
    m_exportBtn   = new QPushButton("Export to DOCX", this);
    toolbar->addWidget(m_periodLabel);
    toolbar->addStretch();
    toolbar->addWidget(m_exportBtn);
    layout->addLayout(toolbar);

    m_view = new QTextBrowser(this);
    m_view->setOpenExternalLinks(false);
    layout->addWidget(m_view, 1);

    connect(m_exportBtn, &QPushButton::clicked, this, &PeriodReportWidget::exportReport);
}

void PeriodReportWidget::setPeriod(int year, int month) {
    const QDate today = QDate::currentDate();
    int startMonth    = 1;
    int periodEnd     = 12;
    if (m_mode == Mode::Biannual) {
        if (month <= 6) {
            startMonth = 1;
            periodEnd  = 6;
        } else {
            startMonth = 7;
            periodEnd  = 12;
        }
    }

    int maxAllowed = periodEnd;
    if (year == today.year()) {
        maxAllowed = std::min(periodEnd, today.month());
    }
    const int latest = m_db.latestRecordedMonth(year, maxAllowed);
    int endMonth     = maxAllowed;
    if (latest >= startMonth && latest <= maxAllowed) {
        endMonth = latest;
    }
    if (endMonth < startMonth) {
        endMonth = startMonth;
    }

    QList<ConsultationReportData> monthly;
    for (int m = startMonth; m <= endMonth; ++m) {
        const HMISData rows     = m_db.fetchHMISData(year, m);
        const ReferralData refs = m_db.fetchReferrals(year, m);
        monthly << buildConsultationReport(rows, refs, year, m);
    }
    m_report = buildPeriodReport(monthly, year, startMonth, endMonth,
                                 m_mode == Mode::Annual);

    const QString prefix = m_mode == Mode::Annual ? "Annual Report" : "Bi-Annual Report";
    m_periodLabel->setText(QString("%1: %2 (%3)")
                               .arg(prefix, m_report.periodLabel(),
                                    QString::number(m_report.monthCount()) + " months"));
    refreshHtml();
}

void PeriodReportWidget::refreshHtml() {
    if (m_mode == Mode::Annual) {
        m_view->setHtml(annualReportHtml(m_report));
    } else {
        m_view->setHtml(biannualReportHtml(m_report));
    }
}

void PeriodReportWidget::exportReport() {
    if (m_report.year <= 0 || m_report.monthCount() == 0) {
        QMessageBox::warning(this, "Export Report", "No report data is available to export.");
        return;
    }

    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsDir.isEmpty()) {
        documentsDir = QDir::homePath();
    }

    QString defaultName;
    QString title;
    if (m_mode == Mode::Annual) {
        defaultName = QString("Annual_Report_%1.docx").arg(m_report.year);
        title       = "Export Annual Report";
    } else {
        const QString half = m_report.startMonth <= 6 ? "H1" : "H2";
        defaultName = QString("BiAnnual_Report_%1_%2.docx").arg(m_report.year).arg(half);
        title       = "Export Bi-Annual Report";
    }

    QString filePath = QFileDialog::getSaveFileName(this, title,
                                                    QDir(documentsDir).filePath(defaultName),
                                                    "Word Documents (*.docx)");
    if (filePath.isEmpty()) {
        return;
    }
    if (!filePath.endsWith(".docx", Qt::CaseInsensitive)) {
        filePath += ".docx";
    }

    QString error;
    const bool ok = m_mode == Mode::Annual
                        ? exportAnnualReportToDocx(filePath, m_report, &error)
                        : exportBiannualReportToDocx(filePath, m_report, &error);
    if (!ok) {
        QMessageBox::critical(this, "Export Error", "Unable to export the report:\n" + error);
        return;
    }
    QMessageBox::information(this, "Export Complete",
                             "Report exported to:\n" + filePath);
}
