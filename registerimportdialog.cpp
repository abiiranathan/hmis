#include "registerimportdialog.hpp"

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QComboBox>
#include <QCompleter>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QImageReader>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressDialog>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

#include "database.hpp"
#include "qrcodegen.hpp"
#include "registercaptureserver.hpp"

namespace {

QString imageFileFilter() {
    return QStringLiteral(
        "Register photos (*.png *.jpg *.jpeg *.bmp *.webp *.tif *.tiff);;All files (*)");
}

QImage loadRegisterImage(const QString& path) {
    QImageReader reader(path);
    reader.setAutoTransform(true);
    return reader.read();
}

QString picturesDirectory() {
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return pictures.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::HomeLocation)
                              : pictures;
}

const QStringList& ocrAgeCategories() {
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

QImage makeQrCodeImage(const QString& text, int targetSize) {
    const qrcodegen::QrCode qr =
        qrcodegen::QrCode::encodeText(text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM);
    const int modules = qr.getSize();
    const int border = 4;
    const int totalModules = modules + (border * 2);
    const int scale = std::max(1, targetSize / totalModules);
    const int dimension = totalModules * scale;

    QImage image(dimension, dimension, QImage::Format_RGB32);
    image.fill(Qt::white);
    QPainter painter(&image);
    painter.setPen(Qt::NoPen);
    painter.setBrush(Qt::black);
    for (int y = 0; y < modules; ++y) {
        for (int x = 0; x < modules; ++x) {
            if (qr.getModule(x, y)) {
                painter.drawRect((x + border) * scale, (y + border) * scale, scale, scale);
            }
        }
    }
    return image;
}

}  // namespace

RegisterImportDialog::RegisterImportDialog(Database& db, const QStringList& standardDiagnoses,
                                           int year, int month, QWidget* parent)
    : QDialog(parent),
      m_db(db),
      m_mapper(standardDiagnoses),
      m_standardDiagnoses(standardDiagnoses),
      m_year(year),
      m_month(month) {
    m_llmSettings = LlmOcrClient::loadSettings();
    setWindowTitle(QStringLiteral("Import Register (Experimental OCR) - %1/%2")
                       .arg(month, 2, 10, QChar('0'))
                       .arg(year));
    resize(1280, 820);
    setMinimumSize(980, 680);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 10, 10, 10);
    mainLayout->setSpacing(8);

    auto* photoRow = new QHBoxLayout();
    m_leftButton = new QPushButton(QStringLiteral("Choose Left / Single Photo…"), this);
    m_rightButton = new QPushButton(QStringLiteral("Choose Right Photo (Optional)…"), this);
    m_phoneButton = new QPushButton(QStringLiteral("Capture from Phone…"), this);
    m_llmSettingsButton = new QPushButton(QStringLiteral("LLM Settings…"), this);
    m_leftLabel = new QLabel(QStringLiteral("No left photo selected"), this);
    m_rightLabel = new QLabel(QStringLiteral("No right photo selected"), this);
    m_leftLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_rightLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_leftLabel->setMinimumWidth(140);
    m_rightLabel->setMinimumWidth(140);
    m_leftLabel->setMaximumWidth(220);
    m_rightLabel->setMaximumWidth(220);
    m_rightLabel->setToolTip(
        QStringLiteral("Optional: leave empty if a single photo shows all columns."));

    photoRow->addWidget(m_leftButton);
    photoRow->addWidget(m_leftLabel, 1);
    photoRow->addWidget(m_rightButton);
    photoRow->addWidget(m_rightLabel, 1);
    photoRow->addWidget(m_phoneButton);
    photoRow->addWidget(m_llmSettingsButton);
    mainLayout->addLayout(photoRow);

    auto* optionsRow = new QHBoxLayout();
    auto* startIpLabel = new QLabel(QStringLiteral("Starting IP:"), this);
    m_startIpEdit = new QLineEdit(this);
    m_startIpEdit->setFixedWidth(90);
    m_startIpEdit->setText(nextIpPreview());
    m_startIpEdit->setToolTip(QStringLiteral(
        "IP number assigned to the first imported row; increments for each saved row."));

    auto* leftOffsetLabel = new QLabel(QStringLiteral("Left start row:"), this);
    m_leftOffsetSpin = new QSpinBox(this);
    m_leftOffsetSpin->setRange(0, 999);
    m_leftOffsetSpin->setValue(0);
    m_leftOffsetSpin->setToolTip(
        QStringLiteral("Skip this many detected rows from the top of the left photo."));

    auto* rightOffsetLabel = new QLabel(QStringLiteral("Right start row:"), this);
    m_rightOffsetSpin = new QSpinBox(this);
    m_rightOffsetSpin->setRange(0, 999);
    m_rightOffsetSpin->setValue(0);
    m_rightOffsetSpin->setToolTip(
        QStringLiteral("Skip this many detected rows from the top of the right photo."));

    m_statusLabel = new QLabel(this);
    m_statusLabel->setWordWrap(true);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));

    m_processButton = new QPushButton(QStringLiteral("Process Photos"), this);
    m_processButton->setDefault(true);

    optionsRow->addWidget(startIpLabel);
    optionsRow->addWidget(m_startIpEdit);
    optionsRow->addSpacing(12);
    optionsRow->addWidget(leftOffsetLabel);
    optionsRow->addWidget(m_leftOffsetSpin);
    optionsRow->addSpacing(12);
    optionsRow->addWidget(rightOffsetLabel);
    optionsRow->addWidget(m_rightOffsetSpin);
    optionsRow->addSpacing(12);
    optionsRow->addWidget(m_statusLabel, 1);
    optionsRow->addWidget(m_processButton);
    mainLayout->addLayout(optionsRow);

    m_table = new QTableWidget(this);
    m_table->setColumnCount(7);
    m_table->setHorizontalHeaderLabels({
        QStringLiteral("Use"),
        QStringLiteral("#"),
        QStringLiteral("Age Category"),
        QStringLiteral("Sex"),
        QStringLiteral("Attendance"),
        QStringLiteral("Diagnosis (mapped)"),
        QStringLiteral("Review"),
    });
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setDefaultSectionSize(44);
    QHeaderView* header = m_table->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(2, QHeaderView::Fixed);
    m_table->setColumnWidth(2, 152);
    header->setSectionResizeMode(3, QHeaderView::Fixed);
    m_table->setColumnWidth(3, 104);
    header->setSectionResizeMode(4, QHeaderView::Fixed);
    m_table->setColumnWidth(4, 112);
    header->setSectionResizeMode(5, QHeaderView::Stretch);
    header->setSectionResizeMode(6, QHeaderView::Stretch);
    mainLayout->addWidget(m_table, 1);

    auto* footer = new QHBoxLayout();
    m_summaryLabel = new QLabel(QStringLiteral("No rows extracted yet."), this);
    m_summaryLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_closeButton = new QPushButton(QStringLiteral("Close"), this);
    m_saveButton = new QPushButton(QStringLiteral("Import Selected Rows"), this);
    m_saveButton->setEnabled(false);
    footer->addWidget(m_summaryLabel, 1);
    footer->addWidget(m_closeButton);
    footer->addWidget(m_saveButton);
    mainLayout->addLayout(footer);

    connect(m_leftButton, &QPushButton::clicked, this, &RegisterImportDialog::chooseLeftImage);
    connect(m_rightButton, &QPushButton::clicked, this, &RegisterImportDialog::chooseRightImage);
    connect(m_phoneButton, &QPushButton::clicked, this, &RegisterImportDialog::captureFromPhone);
    connect(m_llmSettingsButton, &QPushButton::clicked, this, &RegisterImportDialog::configureLlm);
    connect(m_processButton, &QPushButton::clicked, this, &RegisterImportDialog::processPhotos);
    connect(m_saveButton, &QPushButton::clicked, this, &RegisterImportDialog::saveRows);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_table, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem* /*item*/) { updateSummary(); });

    if (m_llmSettings.apiUrl.contains(QStringLiteral("opencode.ai")) &&
        m_llmSettings.apiKey.trimmed().isEmpty()) {
        m_statusLabel->setText(QStringLiteral(
            "No OpenCode Go API key found. Sign in with OpenCode CLI or set it in LLM Settings."));
        m_statusLabel->setStyleSheet(QStringLiteral("color: #b91c1c;"));
    } else {
        m_statusLabel->setText(
            QStringLiteral("Choose one or two register photos, then click Process Photos (%1).")
                .arg(m_llmSettings.model));
    }
}

RegisterImportDialog::~RegisterImportDialog() = default;

QString RegisterImportDialog::nextIpPreview() const {
    QString next = m_db.nextIPNumber(m_year, m_month);
    if (next.trimmed().isEmpty()) {
        next = QStringLiteral("001");
    }
    return next;
}

void RegisterImportDialog::setImage(bool left, const QImage& image, const QString& sourceLabel) {
    if (left) {
        m_leftImage = image;
        m_leftSource = sourceLabel;
        m_leftLabel->setText(sourceLabel);
        m_leftLabel->setToolTip(sourceLabel);
    } else {
        m_rightImage = image;
        m_rightSource = sourceLabel;
        m_rightLabel->setText(sourceLabel);
        m_rightLabel->setToolTip(sourceLabel);
    }
}

void RegisterImportDialog::chooseLeftImage() {
    const QString path =
        QFileDialog::getOpenFileName(this, QStringLiteral("Select Left / Single Register Photo"),
                                     picturesDirectory(), imageFileFilter());
    if (path.isEmpty()) {
        return;
    }
    const QImage image = loadRegisterImage(path);
    if (image.isNull()) {
        QMessageBox::warning(this, QStringLiteral("Invalid Image"),
                             QStringLiteral("Unable to load image:\n%1").arg(path));
        return;
    }
    setImage(true, image, QFileInfo(path).fileName());
    clearTable();
    m_rows.clear();
    updateSummary();
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(QStringLiteral("Ready to process the selected photo(s)."));
}

void RegisterImportDialog::chooseRightImage() {
    const QString path =
        QFileDialog::getOpenFileName(this, QStringLiteral("Select Right Register Photo"),
                                     picturesDirectory(), imageFileFilter());
    if (path.isEmpty()) {
        return;
    }
    const QImage image = loadRegisterImage(path);
    if (image.isNull()) {
        QMessageBox::warning(this, QStringLiteral("Invalid Image"),
                             QStringLiteral("Unable to load image:\n%1").arg(path));
        return;
    }
    setImage(false, image, QFileInfo(path).fileName());
    clearTable();
    m_rows.clear();
    updateSummary();
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(QStringLiteral("Ready to process the selected photo(s)."));
}

void RegisterImportDialog::captureFromPhone() {
    RegisterCaptureServer server;
    QString startError;
    if (!server.start(&startError)) {
        QMessageBox::warning(this, QStringLiteral("Phone Capture"), startError);
        return;
    }
    const QString primaryUrl = server.primaryUrl();
    if (primaryUrl.isEmpty()) {
        server.stop();
        QMessageBox::warning(
            this, QStringLiteral("Phone Capture"),
            startError.isEmpty()
                ? QStringLiteral("No local network interface was found. Connect the computer to "
                                 "the same Wi-Fi network as the phone.")
                : startError);
        return;
    }

    QDialog phoneDialog(this);
    phoneDialog.setWindowTitle(QStringLiteral("Capture Register from Phone"));
    phoneDialog.setMinimumWidth(520);
    auto* layout = new QVBoxLayout(&phoneDialog);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(8);

    auto* instructions = new QLabel(
        QStringLiteral("Connect your phone to the same Wi-Fi network, then open this link on the "
                       "phone (or scan the QR code):"),
        &phoneDialog);
    instructions->setWordWrap(true);
    layout->addWidget(instructions);

    auto* urlRow = new QHBoxLayout();
    auto* urlLabel = new QLabel(primaryUrl, &phoneDialog);
    urlLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    urlLabel->setStyleSheet(QStringLiteral("font-weight: bold; font-size: 14px; color: #0f766e;"));
    urlLabel->setWordWrap(true);
    auto* copyButton = new QPushButton(QStringLiteral("Copy Link"), &phoneDialog);
    urlRow->addWidget(urlLabel, 1);
    urlRow->addWidget(copyButton);
    layout->addLayout(urlRow);

    const QStringList allUrls = server.urls();
    if (allUrls.size() > 1) {
        auto* otherUrlsLabel = new QLabel(
            QStringLiteral("Other addresses: %1").arg(allUrls.mid(1).join(QStringLiteral(", "))),
            &phoneDialog);
        otherUrlsLabel->setWordWrap(true);
        otherUrlsLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        otherUrlsLabel->setStyleSheet(QStringLiteral("color: #64748b; font-size: 11px;"));
        layout->addWidget(otherUrlsLabel);
    }

    auto* qrLabel = new QLabel(&phoneDialog);
    qrLabel->setAlignment(Qt::AlignCenter);
    qrLabel->setPixmap(
        QPixmap::fromImage(makeQrCodeImage(primaryUrl, 260)
                               .scaled(240, 240, Qt::KeepAspectRatio, Qt::FastTransformation)));
    layout->addWidget(qrLabel);

    auto* previewRow = new QHBoxLayout();
    auto* leftPreview = new QLabel(QStringLiteral("Left photo"), &phoneDialog);
    auto* rightPreview = new QLabel(QStringLiteral("Right photo"), &phoneDialog);
    for (QLabel* preview : {leftPreview, rightPreview}) {
        preview->setAlignment(Qt::AlignCenter);
        preview->setFixedSize(220, 150);
        preview->setStyleSheet(QStringLiteral(
            "border: 1px solid #cbd5e1; border-radius: 6px; background: white; color: #94a3b8;"));
        previewRow->addWidget(preview, 1);
    }
    layout->addLayout(previewRow);

    auto* phoneStatus = new QLabel(QStringLiteral("Waiting for photos…"), &phoneDialog);
    phoneStatus->setAlignment(Qt::AlignCenter);
    phoneStatus->setStyleSheet(QStringLiteral("color: #475569;"));
    layout->addWidget(phoneStatus);

    auto* cancelButton = new QPushButton(QStringLiteral("Cancel"), &phoneDialog);
    layout->addWidget(cancelButton, 0, Qt::AlignRight);

    connect(copyButton, &QPushButton::clicked, &phoneDialog,
            [primaryUrl] { QApplication::clipboard()->setText(primaryUrl); });
    connect(cancelButton, &QPushButton::clicked, &phoneDialog, &QDialog::reject);
    connect(&server, &RegisterCaptureServer::imageReceived, &phoneDialog, [&](const QString& side) {
        if (side == QStringLiteral("left")) {
            leftPreview->setPixmap(QPixmap::fromImage(server.leftImage().scaled(
                leftPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            phoneStatus->setText(server.hasRight()
                                     ? QStringLiteral("Both photos received.")
                                     : QStringLiteral("Left photo received. Waiting for "
                                                      "the right photo…"));
        } else {
            rightPreview->setPixmap(QPixmap::fromImage(server.rightImage().scaled(
                rightPreview->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
            phoneStatus->setText(server.hasLeft()
                                     ? QStringLiteral("Both photos received.")
                                     : QStringLiteral("Right photo received. Waiting for "
                                                      "the left photo…"));
        }
    });
    connect(&server, &RegisterCaptureServer::bothImagesReceived, &phoneDialog, [&] {
        phoneStatus->setText(QStringLiteral("Both photos received. Starting extraction…"));
        phoneDialog.accept();
    });

    if (phoneDialog.exec() != QDialog::Accepted) {
        server.stop();
        return;
    }

    const QImage left = server.leftImage();
    const QImage right = server.rightImage();
    server.stop();

    if (!left.isNull()) {
        setImage(true, left, QStringLiteral("Phone (left)"));
    }
    if (!right.isNull()) {
        setImage(false, right, QStringLiteral("Phone (right)"));
    }
    clearTable();
    m_rows.clear();
    updateSummary();
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(QStringLiteral("Photos received from phone."));
    QTimer::singleShot(0, this, &RegisterImportDialog::processPhotos);
}

void RegisterImportDialog::setBusy(bool busy) {
    m_processing = busy;
    m_leftButton->setEnabled(!busy);
    m_rightButton->setEnabled(!busy);
    m_phoneButton->setEnabled(!busy);
    m_processButton->setEnabled(!busy);
    m_saveButton->setEnabled(!busy && !m_rows.isEmpty());
    m_closeButton->setEnabled(!busy);
    m_leftOffsetSpin->setEnabled(!busy);
    m_rightOffsetSpin->setEnabled(!busy);
    m_startIpEdit->setEnabled(!busy);
}

void RegisterImportDialog::clearTable() {
    m_table->setRowCount(0);
    m_table->clearContents();
}

void RegisterImportDialog::configureLlm() {
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("LLM Settings"));
    dialog.setMinimumWidth(540);
    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(14, 14, 14, 14);
    layout->setSpacing(10);

    auto* info = new QLabel(
        QStringLiteral("Uses the OpenCode Go OpenAI-compatible vision API. Register photos are "
                       "sent to this endpoint. The API key is taken from the OpenCode CLI login, "
                       "OPENCODE_API_KEY / OPENCODE_GO_API_KEY, or the key below."),
        &dialog);
    info->setWordWrap(true);
    info->setStyleSheet(QStringLiteral("color: #475569;"));
    layout->addWidget(info);

    auto* form = new QFormLayout();
    auto* urlEdit = new QLineEdit(m_llmSettings.apiUrl, &dialog);
    auto* modelCombo = new QComboBox(&dialog);
    modelCombo->setEditable(true);
    modelCombo->addItems(LlmOcrClient::availableModels());
    modelCombo->setCurrentText(m_llmSettings.model);
    auto* keyEdit = new QLineEdit(m_llmSettings.apiKey, &dialog);
    keyEdit->setEchoMode(QLineEdit::Password);
    keyEdit->setPlaceholderText(QStringLiteral("OpenCode Go API key"));
    auto* reasoningCombo = new QComboBox(&dialog);
    reasoningCombo->setEditable(true);
    reasoningCombo->addItems({
        QStringLiteral("none"),
        QStringLiteral("minimal"),
        QStringLiteral("low"),
        QStringLiteral("medium"),
        QStringLiteral("high"),
        QStringLiteral("xhigh"),
        QStringLiteral("max"),
    });
    reasoningCombo->setCurrentText(m_llmSettings.reasoningEffort);
    reasoningCombo->setToolTip(
        QStringLiteral("Reasoning effort sent to the LLM. 'none' is cheapest; some models "
                       "may require a different value."));
    form->addRow(QStringLiteral("API URL:"), urlEdit);
    form->addRow(QStringLiteral("Model:"), modelCombo);
    form->addRow(QStringLiteral("API key:"), keyEdit);
    form->addRow(QStringLiteral("Reasoning:"), reasoningCombo);
    layout->addLayout(form);

    auto* buttons =
        new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    layout->addWidget(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    m_llmSettings.apiUrl = urlEdit->text().trimmed();
    if (m_llmSettings.apiUrl.isEmpty()) {
        m_llmSettings.apiUrl = LlmOcrClient::defaultApiUrl();
    }
    m_llmSettings.model = modelCombo->currentText().trimmed();
    if (m_llmSettings.model.isEmpty()) {
        m_llmSettings.model = LlmOcrClient::defaultModel();
    }
    m_llmSettings.apiKey = keyEdit->text().trimmed();
    m_llmSettings.reasoningEffort = reasoningCombo->currentText().trimmed();
    if (m_llmSettings.reasoningEffort.isEmpty()) {
        m_llmSettings.reasoningEffort = QStringLiteral("none");
    }
    LlmOcrClient::saveSettings(m_llmSettings);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(
        QStringLiteral("LLM settings saved. Model: %1").arg(m_llmSettings.model));
}

void RegisterImportDialog::processPhotos() {
    if (m_processing) {
        return;
    }
    if (m_leftImage.isNull() && m_rightImage.isNull()) {
        QMessageBox::warning(this, QStringLiteral("Process Photos"),
                             QStringLiteral("Choose at least one register photo first."));
        return;
    }
    if (m_llmSettings.apiUrl.trimmed().isEmpty()) {
        QMessageBox::warning(
            this, QStringLiteral("LLM Settings"),
            QStringLiteral("Configure an LLM API endpoint in LLM Settings first."));
        return;
    }

    setBusy(true);
    m_rows.clear();
    clearTable();
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(QStringLiteral("Sending photos to %1…").arg(m_llmSettings.model));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QCoreApplication::processEvents();

    QProgressDialog progress(
        QStringLiteral("Extracting register rows with %1…").arg(m_llmSettings.model),
        QStringLiteral("Cancel"), 0, 0, this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.show();
    QCoreApplication::processEvents();

    QList<OcrRowResult> results;
    QString error;
    const bool ok = LlmOcrClient::extract(m_llmSettings, m_leftImage, m_rightImage,
                                          m_standardDiagnoses, m_mapper, &results, &error,
                                          [&progress] { return progress.wasCanceled(); });
    progress.close();
    QApplication::restoreOverrideCursor();

    if (!ok) {
        setBusy(false);
        if (error.contains(QStringLiteral("cancelled"))) {
            m_statusLabel->setStyleSheet(QStringLiteral("color: #b45309;"));
            m_statusLabel->setText(QStringLiteral("LLM extraction cancelled."));
        } else {
            QMessageBox::warning(this, QStringLiteral("LLM Extraction Failed"), error);
            m_statusLabel->setStyleSheet(QStringLiteral("color: #b91c1c;"));
            m_statusLabel->setText(QStringLiteral("LLM extraction failed."));
        }
        return;
    }

    for (const OcrRowResult& result : results) {
        ImportRow row;
        row.ocr = result;
        m_rows.append(row);
    }

    populateTable();
    setBusy(false);
    m_statusLabel->setStyleSheet(QStringLiteral("color: #475569;"));
    m_statusLabel->setText(
        QStringLiteral("Extracted %1 row(s) with %2. Review and correct before importing.")
            .arg(m_rows.size())
            .arg(m_llmSettings.model));
    if (m_rows.isEmpty()) {
        QMessageBox::information(
            this, QStringLiteral("No Rows Extracted"),
            QStringLiteral("No register rows were extracted. Try clearer photos."));
    }
}

void RegisterImportDialog::populateTable() {
    m_table->blockSignals(true);
    m_table->setRowCount(0);
    m_table->clearContents();
    m_table->setRowCount(static_cast<int>(m_rows.size()));

    const QColor reviewBackground(254, 249, 195);
    const QColor reviewText(146, 64, 14);
    for (int rowIndex = 0; rowIndex < m_rows.size(); ++rowIndex) {
        ImportRow& row = m_rows[rowIndex];
        row.includeItem = new QTableWidgetItem();
        row.includeItem->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        row.includeItem->setCheckState(Qt::Checked);
        row.includeItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(rowIndex, 0, row.includeItem);

        auto* numberItem = new QTableWidgetItem(QString::number(rowIndex + 1));
        numberItem->setFlags(numberItem->flags() & ~Qt::ItemIsEditable);
        numberItem->setTextAlignment(Qt::AlignCenter);
        m_table->setItem(rowIndex, 1, numberItem);

        row.ageCombo = new QComboBox(m_table);
        row.ageCombo->addItem(QStringLiteral("(unreadable)"), QString());
        for (const QString& category : ocrAgeCategories()) {
            row.ageCombo->addItem(category, category);
        }
        const int ageIndex = row.ageCombo->findData(row.ocr.ageCategory);
        row.ageCombo->setCurrentIndex(ageIndex >= 0 ? ageIndex : 0);
        m_table->setCellWidget(rowIndex, 2, row.ageCombo);

        row.sexCombo = new QComboBox(m_table);
        row.sexCombo->addItem(QStringLiteral("(unreadable)"), QString());
        row.sexCombo->addItem(QStringLiteral("Male"), QStringLiteral("Male"));
        row.sexCombo->addItem(QStringLiteral("Female"), QStringLiteral("Female"));
        const int sexIndex = row.sexCombo->findData(row.ocr.sex);
        row.sexCombo->setCurrentIndex(sexIndex >= 0 ? sexIndex : 0);
        m_table->setCellWidget(rowIndex, 3, row.sexCombo);

        row.attendanceCombo = new QComboBox(m_table);
        row.attendanceCombo->addItem(QStringLiteral("(unreadable)"), QString());
        row.attendanceCombo->addItem(QStringLiteral("YES"), QStringLiteral("YES"));
        row.attendanceCombo->addItem(QStringLiteral("NO"), QStringLiteral("NO"));
        const int attendanceIndex = row.attendanceCombo->findData(row.ocr.newAttendance);
        row.attendanceCombo->setCurrentIndex(attendanceIndex >= 0 ? attendanceIndex : 0);
        m_table->setCellWidget(rowIndex, 4, row.attendanceCombo);

        row.diagnosisEdit = new QLineEdit(m_table);
        row.diagnosisEdit->setText(row.ocr.diagnoses.join(QStringLiteral(", ")));
        row.diagnosisEdit->setPlaceholderText(QStringLiteral("Leave blank if unable to map"));
        row.diagnosisEdit->setToolTip(
            QStringLiteral("Mapped standard diagnoses, comma separated. Free text is mapped using "
                           "the diagnosis aliases when importing."));
        auto* completer = new QCompleter(m_standardDiagnoses, row.diagnosisEdit);
        completer->setCaseSensitivity(Qt::CaseInsensitive);
        completer->setCompletionMode(QCompleter::PopupCompletion);
        row.diagnosisEdit->setCompleter(completer);
        m_table->setCellWidget(rowIndex, 5, row.diagnosisEdit);

        const QString notesText = row.ocr.notes.join(QStringLiteral("; "));
        row.noteItem = new QTableWidgetItem(notesText);
        row.noteItem->setFlags(row.noteItem->flags() & ~Qt::ItemIsEditable);
        row.noteItem->setToolTip(notesText);
        m_table->setItem(rowIndex, 6, row.noteItem);

        if (row.ocr.needsReview) {
            for (QTableWidgetItem* item : {row.includeItem, numberItem, row.noteItem}) {
                if (item != nullptr) {
                    item->setBackground(reviewBackground);
                }
            }
            row.noteItem->setForeground(reviewText);
            const QString reviewStyle =
                QStringLiteral("QComboBox, QLineEdit { background: #fef9c3; }");
            row.ageCombo->setStyleSheet(reviewStyle);
            row.sexCombo->setStyleSheet(reviewStyle);
            row.attendanceCombo->setStyleSheet(reviewStyle);
            row.diagnosisEdit->setStyleSheet(reviewStyle);
        }
    }

    m_table->blockSignals(false);
    updateSummary();
}

void RegisterImportDialog::updateSummary() {
    int included = 0;
    int flagged = 0;
    for (const ImportRow& row : m_rows) {
        if (row.includeItem != nullptr && row.includeItem->checkState() == Qt::Checked) {
            ++included;
        }
        if (row.ocr.needsReview) {
            ++flagged;
        }
    }
    if (m_rows.isEmpty()) {
        m_summaryLabel->setText(QStringLiteral("No rows extracted yet."));
    } else {
        m_summaryLabel->setText(QStringLiteral("%1 row(s) extracted • %2 flagged for review • "
                                               "%3 selected for import • importing into %4/%5")
                                    .arg(m_rows.size())
                                    .arg(flagged)
                                    .arg(included)
                                    .arg(m_month, 2, 10, QChar('0'))
                                    .arg(m_year));
    }
    if (!m_processing) {
        m_saveButton->setEnabled(!m_rows.isEmpty() && included > 0);
    }
}

QStringList RegisterImportDialog::rowDiagnoses(const ImportRow& row, QString* error) const {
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

void RegisterImportDialog::saveRows() {
    struct PendingRow {
        int tableRow = -1;
        QString ageCategory;
        QString sex;
        QString attendance;
        QStringList diagnoses;
    };

    QList<PendingRow> pending;
    for (int i = 0; i < m_rows.size(); ++i) {
        const ImportRow& row = m_rows.at(i);
        if (row.includeItem == nullptr || row.includeItem->checkState() != Qt::Checked) {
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
                                 QStringLiteral("Row %1 has no age category selected. Choose one "
                                                "or untick the row.")
                                     .arg(i + 1));
            return;
        }
        if (pendingRow.sex.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(this, QStringLiteral("Invalid Row"),
                                 QStringLiteral("Row %1 has no sex selected. Choose Male or "
                                                "Female, or untick the row.")
                                     .arg(i + 1));
            return;
        }
        if (pendingRow.attendance.isEmpty()) {
            m_table->selectRow(i);
            QMessageBox::warning(this, QStringLiteral("Invalid Row"),
                                 QStringLiteral("Row %1 has no attendance status selected. Choose "
                                                "YES or NO, or untick the row.")
                                     .arg(i + 1));
            return;
        }
        pending.append(pendingRow);
    }

    if (pending.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("Import Rows"),
                             QStringLiteral("Select at least one row to import."));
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

    QString confirmation = QStringLiteral("Import %1 row(s) into %2/%3?")
                               .arg(pending.size())
                               .arg(m_month, 2, 10, QChar('0'))
                               .arg(m_year);
    if (emptyDiagnosisCount > 0) {
        confirmation += QStringLiteral(
                            "\n\n%1 row(s) have no mapped diagnosis and will be saved "
                            "without a diagnosis.")
                            .arg(emptyDiagnosisCount);
    }
    if (QMessageBox::question(this, QStringLiteral("Import Rows"), confirmation,
                              QMessageBox::Yes | QMessageBox::No,
                              QMessageBox::No) != QMessageBox::Yes) {
        return;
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
    QList<int> savedTableRows;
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
        savedTableRows.append(row.tableRow);
    }

    if (savedCount == pending.size()) {
        m_savedAny = true;
        QMessageBox::information(this, QStringLiteral("Import Complete"),
                                 QStringLiteral("Imported %1 row(s) into %2/%3.")
                                     .arg(savedCount)
                                     .arg(m_month, 2, 10, QChar('0'))
                                     .arg(m_year));
        accept();
        return;
    }

    m_savedAny = savedCount > 0;
    if (savedCount > 0) {
        for (int i = static_cast<int>(savedTableRows.size()) - 1; i >= 0; --i) {
            m_rows.removeAt(savedTableRows.at(i));
        }
        populateTable();
        m_startIpEdit->setText(QString::number(nextIpValue).rightJustified(ipWidth, QChar('0')));
    }
    const QString message =
        failedRow >= 0 ? QStringLiteral(
                             "Row %1 could not be saved. %2 row(s) were saved before the error.\n\n"
                             "Check the IP numbers and try again for the remaining rows.")
                             .arg(failedRow + 1)
                             .arg(savedCount)
                       : QStringLiteral("No rows were saved.");
    QMessageBox::critical(this, QStringLiteral("Import Error"), message);
}
