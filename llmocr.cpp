#include "llmocr.hpp"

#include <QBuffer>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <algorithm>
#include <memory>

namespace {

constexpr int kRequestTimeoutMs = 180000;
constexpr int kMaxImageDimension = 1280;

QString readOpenCodeCliKey() {
    QStringList candidatePaths;
    const QString genericData =
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!genericData.isEmpty()) {
        candidatePaths.append(QDir(genericData).filePath("opencode/opencode.db"));
    }
    candidatePaths.append(QDir::home().filePath(".local/share/opencode/opencode.db"));

    QString dbPath;
    for (const QString& candidate : candidatePaths) {
        if (QFileInfo::exists(candidate)) {
            dbPath = candidate;
            break;
        }
    }
    if (dbPath.isEmpty()) {
        return {};
    }

    const QString connectionName = QStringLiteral("hmis_opencode_credentials_%1")
                                       .arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
    QString apiKey;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
        db.setDatabaseName(dbPath);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (db.open()) {
            QSqlQuery query(db);
            if (query.exec(QStringLiteral(
                    "SELECT value FROM credential WHERE active = 1 AND integration_id IN "
                    "('opencode-go', 'opencode') ORDER BY CASE integration_id "
                    "WHEN 'opencode-go' THEN 0 ELSE 1 END, time_updated DESC"))) {
                while (query.next() && apiKey.isEmpty()) {
                    const QByteArray raw = query.value(0).toString().toUtf8();
                    const QJsonDocument doc = QJsonDocument::fromJson(raw);
                    const QJsonObject obj = doc.object();
                    if (obj.value(QStringLiteral("type")).toString() == QStringLiteral("key")) {
                        apiKey = obj.value(QStringLiteral("key")).toString().trimmed();
                    }
                }
            }
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connectionName);
    return apiKey;
}

QString imageToDataUrl(const QImage& source) {
    if (source.isNull()) {
        return {};
    }
    QImage image = source.convertToFormat(QImage::Format_RGB888);
    if (image.width() > kMaxImageDimension || image.height() > kMaxImageDimension) {
        image = image.scaled(kMaxImageDimension, kMaxImageDimension, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    }
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "JPG", 85);
    return QStringLiteral("data:image/jpeg;base64,") + QString::fromLatin1(bytes.toBase64());
}

QString buildPrompt(bool hasLeft, bool hasRight, const QStringList& standardDiagnoses) {
    QString prompt;
    if (hasLeft && hasRight) {
        prompt = QStringLiteral(
            "You extract structured data from photos of a medical register.\n"
            "You receive two photos of facing pages of an HMIS OPD attendance "
            "register:\n"
            "- Image 1 is the left page (patient details such as serial number, "
            "name, age, sex, residence).\n"
            "- Image 2 is the right page (classification ticks, signs & symptoms, "
            "diagnosis).\n"
            "Data rows correspond one-to-one top-to-bottom across both pages. "
            "Align rows by the horizontal grid lines. Skip headers, blank rows, "
            "and rows with no patient data.\n\n");
    } else {
        prompt = QStringLiteral(
            "You extract structured data from a photo of an HMIS OPD attendance register.\n"
            "The single image may show one or more columns of the register. Skip headers, blank "
            "rows, and rows with no patient data.\n\n");
    }

    prompt += QStringLiteral(
        "For each data row extract:\n"
        "- age: copy the age exactly as written (e.g. 26, 9/12, 4 9/12, 3mnts, 3 1/2 yr). Do "
        "not round or simplify. Leave \"\" if unreadable.\n"
        "- sex: \"Male\" or \"Female\". Look carefully at the Sex column. If the cell only shows "
        "printed \"M/F\" and neither letter is clearly marked/written, return \"\" - do NOT "
        "guess from the patient's name.\n"
        "- attendance: look ONLY at the Classification (Tick) columns: if the New-Attendance "
        "column is ticked return \"YES\"; if the Re-Attendance column is ticked return \"NO\"; "
        "otherwise \"\". Do not confuse Signs & Symptoms with diagnosis.\n"
        "- diagnosis: the diagnosis text as written in the Diagnosis column (preserve multiple "
        "diagnoses if present). Leave \"\" if unreadable.\n"
        "- standard_diagnoses: array of the closest matching HMIS 105 diagnoses chosen ONLY from "
        "STANDARD_DIAGNOSES below. Return [] if no confident match. Never invent names.\n\n"
        "Return ONLY valid JSON, no markdown, with this exact schema:\n"
        "{\"rows\":[{\"age\":\"\",\"sex\":\"\",\"attendance\":\"\",\"diagnosis\":\"\","
        "\"standard_diagnoses\":[]}]}\n\n"
        "STANDARD_DIAGNOSES:\n");

    for (const QString& diagnosis : standardDiagnoses) {
        const QString trimmed = diagnosis.trimmed();
        if (!trimmed.isEmpty()) {
            prompt += trimmed;
            prompt += '\n';
        }
    }
    return prompt;
}

QString scalarToText(const QJsonValue& value) {
    if (value.isString()) {
        return value.toString();
    }
    if (value.isDouble()) {
        const double number = value.toDouble();
        if (number == static_cast<double>(static_cast<qint64>(number))) {
            return QString::number(static_cast<qint64>(number));
        }
        return QString::number(number, 'g', 12);
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    return {};
}

QString valueToText(const QJsonValue& value) {
    if (value.isArray()) {
        QStringList parts;
        const QJsonArray items = value.toArray();
        for (const auto& item : items) {
            const QString text = scalarToText(item).trimmed();
            if (!text.isEmpty()) {
                parts.append(text);
            }
        }
        return parts.join(QStringLiteral(", "));
    }
    return scalarToText(value);
}

QString firstRowText(const QJsonObject& row, std::initializer_list<const char*> keys) {
    for (const char* key : keys) {
        const QString text = valueToText(row.value(QString::fromLatin1(key))).trimmed();
        if (!text.isEmpty()) {
            return text;
        }
    }
    return {};
}

QString messageContent(const QJsonObject& root) {
    const QJsonArray choices = root.value(QStringLiteral("choices")).toArray();
    if (choices.isEmpty()) {
        return {};
    }
    const QJsonObject message =
        choices.first().toObject().value(QStringLiteral("message")).toObject();
    const QJsonValue content = message.value(QStringLiteral("content"));
    if (content.isString()) {
        return content.toString();
    }
    if (content.isArray()) {
        QStringList parts;
        const QJsonArray contentParts = content.toArray();
        for (const auto& part : contentParts) {
            if (part.isString()) {
                parts.append(part.toString());
                continue;
            }
            const QJsonObject partObject = part.toObject();
            const QString text = valueToText(partObject.value(QStringLiteral("text")));
            if (!text.isEmpty()) {
                parts.append(text);
            }
        }
        return parts.join(QStringLiteral("\n"));
    }
    return {};
}

QString extractJsonPayload(const QString& content) {
    const qsizetype objectStart = content.indexOf('{');
    const qsizetype objectEnd = content.lastIndexOf('}');
    if (objectStart >= 0 && objectEnd > objectStart) {
        return content.mid(objectStart, objectEnd - objectStart + 1);
    }
    const qsizetype arrayStart = content.indexOf('[');
    const qsizetype arrayEnd = content.lastIndexOf(']');
    if (arrayStart >= 0 && arrayEnd > arrayStart) {
        return content.mid(arrayStart, arrayEnd - arrayStart + 1);
    }
    return content.trimmed();
}

QString httpErrorMessage(const QByteArray& body, int statusCode) {
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (doc.isObject()) {
        const QJsonObject root = doc.object();
        const QJsonObject errorObject = root.value(QStringLiteral("error")).toObject();
        const QString errorMessage = errorObject.value(QStringLiteral("message")).toString();
        if (!errorMessage.isEmpty()) {
            return QStringLiteral("HTTP %1: %2").arg(statusCode).arg(errorMessage);
        }
        const QString rootMessage = root.value(QStringLiteral("message")).toString();
        if (!rootMessage.isEmpty()) {
            return QStringLiteral("HTTP %1: %2").arg(statusCode).arg(rootMessage);
        }
    }
    QString snippet = QString::fromUtf8(body).trimmed();
    if (snippet.size() > 400) {
        snippet = snippet.left(400) + QStringLiteral("…");
    }
    return QStringLiteral("HTTP %1: %2").arg(statusCode).arg(snippet);
}

QStringList mapStandardDiagnoses(const QJsonValue& value, const DiagnosisMapper& mapper) {
    QStringList mapped;
    const auto addText = [&](const QString& text) {
        for (const QString& diagnosis : mapper.mapToStandard(text)) {
            if (!mapped.contains(diagnosis)) {
                mapped.append(diagnosis);
            }
        }
    };
    if (value.isArray()) {
        const QJsonArray items = value.toArray();
        for (const auto& item : items) {
            const QString text = valueToText(item).trimmed();
            if (!text.isEmpty()) {
                addText(text);
            }
        }
    } else {
        const QString text = valueToText(value).trimmed();
        if (!text.isEmpty()) {
            addText(text);
        }
    }
    return mapped;
}

}  // namespace

QString LlmOcrClient::defaultApiUrl() {
    return QStringLiteral("https://opencode.ai/inference/go/v1/chat/completions");
}

QString LlmOcrClient::defaultModel() { return QStringLiteral("gpt-5.6-luna"); }

QStringList LlmOcrClient::availableModels() {
    return {
        QStringLiteral("gpt-5.6-luna"),
        QStringLiteral("gpt-6-luna"),
        QStringLiteral("claude-haiku-5-5"),
        QStringLiteral("deepseek-v4.1-flash"),
        QStringLiteral("deepseek-v4.1-flash-fast"),
        QStringLiteral("glm-5.3-flash"),
        QStringLiteral("qwen3.8-flash"),
        QStringLiteral("qwen3.8-max"),
        QStringLiteral("qwen4-max"),
        QStringLiteral("minimax-m3.1-flash"),
        QStringLiteral("hy4-flash"),
        QStringLiteral("muse-ember-1.1"),
        QStringLiteral("grok-4.7"),
        QStringLiteral("kimi-k3.2-flash"),
    };
}

LlmOcrSettings LlmOcrClient::loadSettings() {
    QSettings store;
    LlmOcrSettings settings;

    settings.apiUrl = store
                          .value(QStringLiteral("ocr/llmApiUrl"),
                                 qEnvironmentVariable("HMIS_LLM_API_URL").trimmed())
                          .toString()
                          .trimmed();
    if (settings.apiUrl.isEmpty()) {
        settings.apiUrl = defaultApiUrl();
    }

    settings.model =
        store
            .value(QStringLiteral("ocr/llmModel"), qEnvironmentVariable("HMIS_LLM_MODEL").trimmed())
            .toString()
            .trimmed();
    if (settings.model.isEmpty()) {
        settings.model = defaultModel();
    }

    settings.apiKey = store
                          .value(QStringLiteral("ocr/llmApiKey"),
                                 qEnvironmentVariable("HMIS_LLM_API_KEY").trimmed())
                          .toString()
                          .trimmed();
    if (settings.apiKey.isEmpty()) {
        settings.apiKey = qEnvironmentVariable("OPENCODE_API_KEY").trimmed();
    }
    if (settings.apiKey.isEmpty()) {
        settings.apiKey = qEnvironmentVariable("OPENCODE_GO_API_KEY").trimmed();
    }
    if (settings.apiKey.isEmpty()) {
        settings.apiKey = readOpenCodeCliKey();
    }

    settings.sessionId = store.value(QStringLiteral("ocr/llmSessionId")).toString().trimmed();
    if (settings.sessionId.isEmpty()) {
        settings.sessionId =
            QStringLiteral("hmis-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
        store.setValue(QStringLiteral("ocr/llmSessionId"), settings.sessionId);
    }
    return settings;
}

void LlmOcrClient::saveSettings(const LlmOcrSettings& settings) {
    QSettings store;
    store.setValue(QStringLiteral("ocr/llmApiUrl"), settings.apiUrl.trimmed());
    store.setValue(QStringLiteral("ocr/llmModel"), settings.model.trimmed());
    store.setValue(QStringLiteral("ocr/llmApiKey"), settings.apiKey.trimmed());
    store.setValue(QStringLiteral("ocr/llmReasoningEffort"), settings.reasoningEffort.trimmed());
    store.setValue(QStringLiteral("ocr/llmSessionId"), settings.sessionId);
}

bool LlmOcrClient::extract(const LlmOcrSettings& settings, const QImage& leftImage,
                           const QImage& rightImage, const QStringList& standardDiagnoses,
                           const DiagnosisMapper& mapper, QList<OcrRowResult>* rows, QString* error,
                           const std::function<bool()>& isCancelled) {
    if (rows == nullptr) {
        return false;
    }

    rows->clear();
    const auto fail = [&](const QString& message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };

    if (leftImage.isNull() && rightImage.isNull()) {
        return fail(QStringLiteral("No register photo was provided."));
    }
    if (settings.apiUrl.trimmed().isEmpty()) {
        return fail(QStringLiteral("No LLM API endpoint is configured."));
    }
    if (settings.model.trimmed().isEmpty()) {
        return fail(QStringLiteral("No LLM model is configured."));
    }
    if (settings.apiUrl.contains(QStringLiteral("opencode.ai")) &&
        settings.apiKey.trimmed().isEmpty()) {
        return fail(QStringLiteral(
            "No OpenCode Go API key was found.\n\nSign in with the OpenCode CLI, set "
            "OPENCODE_API_KEY, or enter a key in LLM Settings."));
    }

    const bool hasLeft = !leftImage.isNull();
    const bool hasRight = !rightImage.isNull();

    QJsonArray content;
    content.append(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("text")},
        {QStringLiteral("text"), buildPrompt(hasLeft, hasRight, standardDiagnoses)},
    });
    const auto appendImage = [&](const QImage& image) {
        const QString dataUrl = imageToDataUrl(image);
        if (dataUrl.isEmpty()) {
            return;
        }
        content.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("image_url")},
            {QStringLiteral("image_url"), QJsonObject{{QStringLiteral("url"), dataUrl}}},
        });
    };
    if (hasLeft) {
        appendImage(leftImage);
    }
    if (hasRight) {
        appendImage(rightImage);
    }

    QJsonObject systemMessage;
    systemMessage.insert(QStringLiteral("role"), QStringLiteral("system"));
    systemMessage.insert(QStringLiteral("content"),
                         QStringLiteral("You extract structured data from photos of medical "
                                        "registers. Respond with JSON only."));
    QJsonObject userMessage;
    userMessage.insert(QStringLiteral("role"), QStringLiteral("user"));
    userMessage.insert(QStringLiteral("content"), content);

    QJsonArray messages;
    messages.append(systemMessage);
    messages.append(userMessage);

    QJsonObject requestBody{
        {QStringLiteral("model"), settings.model.trimmed()},
        {QStringLiteral("messages"), messages},
        {QStringLiteral("temperature"), 0},
    };
    if (!settings.reasoningEffort.trimmed().isEmpty()) {
        requestBody.insert(QStringLiteral("reasoning_effort"), settings.reasoningEffort.trimmed());
    }

    QNetworkAccessManager manager;
    QNetworkRequest request(QUrl(settings.apiUrl.trimmed()));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("User-Agent", "HMIS-Register-OCR/1.0");
    if (!settings.sessionId.isEmpty()) {
        request.setRawHeader("x-opencode-session", settings.sessionId.toUtf8());
    }
    if (!settings.apiKey.trimmed().isEmpty()) {
        request.setRawHeader("Authorization",
                             QByteArray("Bearer ") + settings.apiKey.trimmed().toUtf8());
    }

    const QByteArray payload = QJsonDocument(requestBody).toJson(QJsonDocument::Compact);
    const std::unique_ptr<QNetworkReply> reply(manager.post(request, payload));

    QEventLoop loop;
    bool timedOut = false;
    bool cancelled = false;
    QTimer timeoutTimer;
    timeoutTimer.setSingleShot(true);
    QObject::connect(&timeoutTimer, &QTimer::timeout, &loop, [&] {
        timedOut = true;
        reply->abort();
    });
    QTimer cancelTimer;
    cancelTimer.setInterval(100);
    if (isCancelled) {
        QObject::connect(&cancelTimer, &QTimer::timeout, &loop, [&] {
            if (isCancelled()) {
                cancelled = true;
                reply->abort();
            }
        });
        cancelTimer.start();
    }
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    timeoutTimer.start(kRequestTimeoutMs);
    loop.exec();
    timeoutTimer.stop();
    cancelTimer.stop();

    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray responseBody = reply->readAll();
    if (cancelled) {
        return fail(QStringLiteral("LLM extraction was cancelled."));
    }
    if (timedOut) {
        return fail(QStringLiteral("LLM request timed out after %1 seconds.")
                        .arg(kRequestTimeoutMs / 1000));
    }
    if (reply->error() != QNetworkReply::NoError) {
        if (statusCode > 0) {
            return fail(httpErrorMessage(responseBody, statusCode));
        }
        return fail(QStringLiteral("LLM request failed: %1").arg(reply->errorString()));
    }
    if (statusCode >= 400) {
        return fail(httpErrorMessage(responseBody, statusCode));
    }

    QJsonParseError outerError;
    const QJsonDocument outerDoc = QJsonDocument::fromJson(responseBody, &outerError);
    if (outerError.error != QJsonParseError::NoError || !outerDoc.isObject()) {
        return fail(
            QStringLiteral("Invalid response JSON from LLM: %1").arg(outerError.errorString()));
    }
    const QString contentText = messageContent(outerDoc.object());
    if (contentText.trimmed().isEmpty()) {
        return fail(QStringLiteral("LLM response did not contain any message content."));
    }

    const QString jsonText = extractJsonPayload(contentText);
    QJsonParseError jsonError;
    const QJsonDocument parsed = QJsonDocument::fromJson(jsonText.toUtf8(), &jsonError);

    QJsonArray rowArray;
    if (parsed.isObject()) {
        const QJsonObject root = parsed.object();
        rowArray = root.value(QStringLiteral("rows")).toArray();
    } else if (parsed.isArray()) {
        rowArray = parsed.array();
    } else {
        return fail(QStringLiteral("Could not parse the LLM output as JSON: %1\n\n%2")
                        .arg(jsonError.errorString(), contentText.left(500)));
    }

    if (rowArray.isEmpty()) {
        return fail(QStringLiteral("The LLM returned no rows.\n\n%1").arg(contentText.left(500)));
    }

    const QJsonArray rowsArray = rowArray;
    for (const auto& rowValue : rowsArray) {
        if (!rowValue.isObject()) {
            continue;
        }
        const QJsonObject rowObject = rowValue.toObject();
        const QString ageText =
            firstRowText(rowObject, {"age", "age_text", "age_range"}).simplified();
        const QString sexText = firstRowText(rowObject, {"sex", "gender"}).simplified();
        const QString attendanceText =
            firstRowText(rowObject, {"attendance", "attendance_status"}).simplified();
        const QString diagnosisText =
            firstRowText(rowObject, {"diagnosis", "diagnoses", "diagnosis_text"}).simplified();

        if (ageText.isEmpty() && sexText.isEmpty() && attendanceText.isEmpty() &&
            diagnosisText.isEmpty()) {
            continue;
        }

        OcrRowResult row;
        row.rawText =
            QStringLiteral("LLM -> age: %1 | sex: %2 | attendance: %3 | diagnosis: %4")
                .arg(ageText.isEmpty() ? QStringLiteral("(blank)") : ageText,
                     sexText.isEmpty() ? QStringLiteral("(blank)") : sexText,
                     attendanceText.isEmpty() ? QStringLiteral("(blank)") : attendanceText,
                     diagnosisText.isEmpty() ? QStringLiteral("(blank)") : diagnosisText);
        row.ageCategory = parseAgeToCategory(ageText);
        row.sex = parseSexValue(sexText);
        row.newAttendance = parseAttendanceValue(attendanceText);
        row.diagnosisText = diagnosisText;

        QStringList diagnoses =
            mapStandardDiagnoses(rowObject.value(QStringLiteral("standard_diagnoses")), mapper);
        if (diagnoses.isEmpty() && !diagnosisText.isEmpty()) {
            diagnoses = mapper.mapToStandard(diagnosisText);
        }
        row.diagnoses = diagnoses;

        if (row.ageCategory.isEmpty()) {
            row.notes.append(QStringLiteral("Age not recognized"));
        }
        if (row.sex.isEmpty()) {
            row.notes.append(QStringLiteral("Sex not recognized"));
        }
        if (row.newAttendance.isEmpty()) {
            row.notes.append(QStringLiteral("Attendance not recognized"));
        }
        if (row.diagnoses.isEmpty()) {
            if (!diagnosisText.isEmpty()) {
                row.notes.append(QStringLiteral("Diagnosis not mapped: %1").arg(diagnosisText));
            } else {
                row.notes.append(QStringLiteral("Diagnosis not recognized"));
            }
        }
        row.needsReview = !row.notes.isEmpty();
        rows->append(row);
    }

    if (rows->isEmpty()) {
        return fail(QStringLiteral("No usable rows were returned by the LLM."));
    }
    return true;
}
