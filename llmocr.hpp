#ifndef LLMOCR_HPP
#define LLMOCR_HPP

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>

#include "registerocr.hpp"

struct LlmOcrSettings {
    QString apiUrl;
    QString model;
    QString apiKey;
    QString sessionId;
    QString reasoningEffort;
};

class LlmOcrClient {
  public:
    [[nodiscard]] static LlmOcrSettings loadSettings();
    static void saveSettings(const LlmOcrSettings& settings);
    [[nodiscard]] static QStringList availableModels();
    [[nodiscard]] static QString defaultApiUrl();
    [[nodiscard]] static QString defaultModel();

    [[nodiscard]] static bool extract(const LlmOcrSettings& settings, const QImage& leftImage,
                                      const QImage& rightImage,
                                      const QStringList& standardDiagnoses,
                                      const DiagnosisMapper& mapper, QList<OcrRowResult>* rows,
                                      QString* error,
                                      const std::function<bool()>& isCancelled = {});
};

#endif  // LLMOCR_HPP
