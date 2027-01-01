#include "consultationreport.hpp"

#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "docxexport.hpp"
#include "reporthtml.hpp"

ConsultationReportWidget::ConsultationReportWidget(Database& db, QWidget* parent)
    : QWidget(parent), m_db(db) {
    m_layout = new QVBoxLayout(this);
    m_layout->setContentsMargins(8, 8, 8, 8);
    m_layout->setSpacing(6);

    auto* toolbar = new QHBoxLayout();
    m_periodLabel = new QLabel(this);
    m_periodLabel->setStyleSheet("font-weight: bold; color: #1a5fb4;");
    m_exportBtn = new QPushButton("Export to DOCX", this);
    toolbar->addWidget(m_periodLabel);
    toolbar->addStretch();
    toolbar->addWidget(m_exportBtn);
    m_layout->addLayout(toolbar);

    m_view = new QTextBrowser(this);
    m_view->setOpenExternalLinks(false);
    m_layout->addWidget(m_view, 1);

    connect(m_exportBtn, &QPushButton::clicked, this, &ConsultationReportWidget::exportReport);
}

void ConsultationReportWidget::setReferralWidget(QWidget* widget) {
    if (widget == nullptr) {
        return;
    }
    m_layout->insertWidget(0, widget);
}

void ConsultationReportWidget::setPeriod(int year, int month) {
    const HMISData rows = m_db.fetchHMISData(year, month);
    const ReferralData referralRows = m_db.fetchReferrals(year, month);
    m_report = buildConsultationReport(rows, referralRows, year, month);

    const QString monthName = QLocale(QLocale::English).monthName(month, QLocale::LongFormat);
    m_periodLabel->setText(QString("Report period: %1 %2").arg(monthName).arg(year));
    refreshHtml();
}

void ConsultationReportWidget::refreshHtml() { m_view->setHtml(consultationReportHtml(m_report)); }

void ConsultationReportWidget::exportReport() {
    if (m_report.year <= 0 || m_report.month <= 0) {
        QMessageBox::warning(this, "Export Report", "No report data is available to export.");
        return;
    }

    const QString monthName =
        QLocale(QLocale::English).monthName(m_report.month, QLocale::LongFormat);
    const QString defaultName =
        QString("Consultation_Report_%1_%2.docx").arg(monthName).arg(m_report.year);
    QString documentsDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (documentsDir.isEmpty()) {
        documentsDir = QDir::homePath();
    }

    QString filePath = QFileDialog::getSaveFileName(this, "Export Consultation Report",
                                                    QDir(documentsDir).filePath(defaultName),
                                                    "Word Documents (*.docx)");
    if (filePath.isEmpty()) {
        return;
    }
    if (!filePath.endsWith(".docx", Qt::CaseInsensitive)) {
        filePath += ".docx";
    }

    QString error;
    if (!exportConsultationReportToDocx(filePath, m_report, &error)) {
        QMessageBox::critical(this, "Export Error", "Unable to export the report:\n" + error);
        return;
    }
    QMessageBox::information(this, "Export Complete",
                             "Consultation report exported to:\n" + filePath);
}
