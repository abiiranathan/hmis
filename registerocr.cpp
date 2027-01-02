#include "registerocr.hpp"

#include <QFile>
#include <QRegularExpression>
#include <QSet>
#include <QTextStream>
#include <algorithm>
#include <cmath>

namespace {

QString normalizeForMatch(const QString& text) {
    QString normalized;
    normalized.reserve(text.size());
    for (const QChar ch : text) {
        if (ch == '\'' || ch == '`') {
            continue;
        }
        if (ch.isLetterOrNumber()) {
            normalized.append(ch.toLower());
        } else if (!normalized.isEmpty() && !normalized.endsWith(' ')) {
            normalized.append(' ');
        }
    }
    return normalized.trimmed();
}

QString compactNormalized(const QString& text) {
    QString compact;
    for (const QChar ch : text) {
        if (ch.isLetterOrNumber()) {
            compact.append(ch.toLower());
        }
    }
    return compact;
}

QStringList tokenize(const QString& normalized) {
    return normalized.split(' ', Qt::SkipEmptyParts);
}

int editDistance(const QString& a, const QString& b) {
    const int aLen = static_cast<int>(a.size());
    const int bLen = static_cast<int>(b.size());
    if (aLen == 0) {
        return bLen;
    }
    if (bLen == 0) {
        return aLen;
    }

    std::vector<int> previous(static_cast<std::size_t>(bLen + 1));
    std::vector<int> current(static_cast<std::size_t>(bLen + 1));
    for (int j = 0; j <= bLen; ++j) {
        previous[static_cast<std::size_t>(j)] = j;
    }
    for (int i = 1; i <= aLen; ++i) {
        current[0] = i;
        for (int j = 1; j <= bLen; ++j) {
            const int cost = a.at(i - 1) == b.at(j - 1) ? 0 : 1;
            const int deletion = previous[static_cast<std::size_t>(j)] + 1;
            const int insertion = current[static_cast<std::size_t>(j - 1)] + 1;
            const int substitution = previous[static_cast<std::size_t>(j - 1)] + cost;
            current[static_cast<std::size_t>(j)] = std::min({deletion, insertion, substitution});
        }
        previous.swap(current);
    }
    return previous[static_cast<std::size_t>(bLen)];
}

double tokenDice(const QStringList& a, const QStringList& b) {
    if (a.isEmpty() || b.isEmpty()) {
        return 0.0;
    }
    QSet<QString> setA;
    QSet<QString> setB;
    for (const QString& token : a) {
        setA.insert(token);
    }
    for (const QString& token : b) {
        setB.insert(token);
    }
    int intersection = 0;
    for (const QString& token : setA) {
        if (setB.contains(token)) {
            ++intersection;
        }
    }
    return 2.0 * static_cast<double>(intersection) / static_cast<double>(setA.size() + setB.size());
}

const QString& zeroTo28DaysCategory() {
    static const QString value = QStringLiteral("0 - 28 days");
    return value;
}

const QString& days29To4YearsCategory() {
    static const QString value = QStringLiteral("29 days - 4 years");
    return value;
}

const QString& fiveYearsCategory() {
    static const QString value = QStringLiteral("5 years");
    return value;
}

const QString& years5To9Category() {
    static const QString value = QStringLiteral("5 - 9 years");
    return value;
}

const QString& years6To9Category() {
    static const QString value = QStringLiteral("6 - 9 years");
    return value;
}

const QString& years10To19Category() {
    static const QString value = QStringLiteral("10 - 19 years");
    return value;
}

const QString& years20AndAboveCategory() {
    static const QString value = QStringLiteral("20 years and above");
    return value;
}

QString categoryForYears(int years) {
    if (years <= 0) {
        return {};
    }
    if (years < 5) {
        return days29To4YearsCategory();
    }
    if (years == 5) {
        return fiveYearsCategory();
    }
    if (years <= 9) {
        return years6To9Category();
    }
    if (years <= 19) {
        return years10To19Category();
    }
    return years20AndAboveCategory();
}

QString categoryForMonths(int months) {
    if (months <= 0) {
        return {};
    }
    if (months < 12) {
        return days29To4YearsCategory();
    }
    const int years = months / 12;
    if (years < 5) {
        return days29To4YearsCategory();
    }
    if (years == 5) {
        return fiveYearsCategory();
    }
    if (years <= 9) {
        return years6To9Category();
    }
    if (years <= 19) {
        return years10To19Category();
    }
    return years20AndAboveCategory();
}

QString categoryForDays(int days) {
    if (days <= 0) {
        return {};
    }
    if (days <= 28) {
        return zeroTo28DaysCategory();
    }
    const double years = static_cast<double>(days) / 365.25;
    if (years < 5.0) {
        return days29To4YearsCategory();
    }
    if (years < 6.0) {
        return fiveYearsCategory();
    }
    if (years < 10.0) {
        return years6To9Category();
    }
    if (years < 20.0) {
        return years10To19Category();
    }
    return years20AndAboveCategory();
}

QString normalizedAgeCategoryLookup(const QString& raw) {
    static const QHash<QString, QString> categories = {
        {normalizeForMatch("0 - 28 days"), zeroTo28DaysCategory()},
        {normalizeForMatch("0 - 28d"), zeroTo28DaysCategory()},
        {normalizeForMatch("0 to 28 days"), zeroTo28DaysCategory()},
        {normalizeForMatch("29 days - 4 years"), days29To4YearsCategory()},
        {normalizeForMatch("29d - 4yrs"), days29To4YearsCategory()},
        {normalizeForMatch("29 days to 4 years"), days29To4YearsCategory()},
        {normalizeForMatch("5 years"), fiveYearsCategory()},
        {normalizeForMatch("5 yrs"), fiveYearsCategory()},
        {normalizeForMatch("5 - 9 years"), years5To9Category()},
        {normalizeForMatch("5-9 years"), years5To9Category()},
        {normalizeForMatch("6 - 9 years"), years6To9Category()},
        {normalizeForMatch("6-9 years"), years6To9Category()},
        {normalizeForMatch("10 - 19 years"), years10To19Category()},
        {normalizeForMatch("10-19 years"), years10To19Category()},
        {normalizeForMatch("20 years and above"), years20AndAboveCategory()},
        {normalizeForMatch("20 years +"), years20AndAboveCategory()},
        {normalizeForMatch("20+ years"), years20AndAboveCategory()},
    };
    return categories.value(normalizeForMatch(raw));
}

QString titleFromPlainAge(const QString& text) {
    if (!QRegularExpression("^\\d{1,3}$").match(text).hasMatch()) {
        return {};
    }
    if (text.size() > 1 && text.startsWith('0')) {
        return {};
    }
    bool ok = false;
    const int value = text.toInt(&ok);
    if (!ok || value <= 0 || value > 120) {
        return {};
    }
    return categoryForYears(value);
}

double ageValueYears(const QString& numberText) {
    bool ok = false;
    const double value = numberText.toDouble(&ok);
    return ok ? value : 0.0;
}

struct ParsedAge {
    QString category;
    bool explicitUnit = false;
};

ParsedAge parseAgeDetailed(const QString& raw) {
    const QString text = raw.trimmed().toLower();
    if (text.isEmpty()) {
        return {};
    }

    const QString canonical = normalizedAgeCategoryLookup(text);
    if (!canonical.isEmpty()) {
        return {
            .category = canonical,
            .explicitUnit = true,
        };
    }

    if (const QString plain = titleFromPlainAge(text); !plain.isEmpty()) {
        return {
            .category = plain,
            .explicitUnit = false,
        };
    }

    static const QRegularExpression mixedYearsRegex(
        R"(^(\d+)\s+(\d+)\s*/\s*(\d+)\s*(?:yrs?|years?|y)?\.?$)");
    const auto mixedMatch = mixedYearsRegex.match(text);
    if (mixedMatch.hasMatch()) {
        const int whole = mixedMatch.captured(1).toInt();
        const int numerator = mixedMatch.captured(2).toInt();
        const int denominator = mixedMatch.captured(3).toInt();
        if (denominator > 0) {
            const double years =
                static_cast<double>(whole) + (static_cast<double>(numerator) / denominator);
            return {
                .category = categoryForMonths(static_cast<int>(std::lround(years * 12.0))),
                .explicitUnit = true,
            };
        }
    }

    static const QRegularExpression fractionRegex(R"(^(\d+)\s*/\s*(\d+)$)");
    const auto fractionMatch = fractionRegex.match(text);
    if (fractionMatch.hasMatch()) {
        const int numerator = fractionMatch.captured(1).toInt();
        const int denominator = fractionMatch.captured(2).toInt();
        if (denominator == 12) {
            return {
                .category = categoryForMonths(numerator),
                .explicitUnit = true,
            };
        }
        if (denominator == 52) {
            return {
                .category = categoryForDays(numerator * 7),
                .explicitUnit = true,
            };
        }
        if (denominator == 7) {
            return {
                .category = categoryForDays(numerator),
                .explicitUnit = true,
            };
        }
        if (denominator == 365) {
            return {
                .category = categoryForDays(numerator),
                .explicitUnit = true,
            };
        }
        return {};
    }

    const auto parseUnit = [&](const QString& pattern, const QString& unit) -> ParsedAge {
        const QRegularExpression regex(pattern);
        const auto match = regex.match(text);
        if (!match.hasMatch()) {
            return {};
        }
        const double value = ageValueYears(match.captured(1));
        if (value <= 0.0) {
            return {};
        }
        if (unit == "days") {
            return {
                .category = categoryForDays(static_cast<int>(std::lround(value))),
                .explicitUnit = true,
            };
        }
        if (unit == "weeks") {
            return {
                .category = categoryForDays(static_cast<int>(std::lround(value * 7.0))),
                .explicitUnit = true,
            };
        }
        if (unit == "months") {
            return {
                .category = categoryForMonths(static_cast<int>(std::lround(value))),
                .explicitUnit = true,
            };
        }
        return {
            .category = categoryForMonths(static_cast<int>(std::lround(value * 12.0))),
            .explicitUnit = true,
        };
    };

    ParsedAge days = parseUnit(R"(^(\d+(?:\.\d+)?)\s*(?:days?|d)\.?$)", QStringLiteral("days"));
    if (!days.category.isEmpty()) {
        return days;
    }
    ParsedAge weeks =
        parseUnit(R"(^(\d+(?:\.\d+)?)\s*(?:wks?|weeks?|w)\.?$)", QStringLiteral("weeks"));
    if (!weeks.category.isEmpty()) {
        return weeks;
    }
    ParsedAge months = parseUnit(R"(^(\d+(?:\.\d+)?)\s*(?:mnts?|mths?|mnths?|mos?|months?|m)\.?$)",
                                 QStringLiteral("months"));
    if (!months.category.isEmpty()) {
        return months;
    }
    ParsedAge years =
        parseUnit(R"(^(\d+(?:\.\d+)?)\s*(?:yrs?|years?|y)\.?$)", QStringLiteral("years"));
    if (!years.category.isEmpty()) {
        return years;
    }
    return {};
}

}  // namespace

DiagnosisMapper::DiagnosisMapper(const QStringList& standardDiagnoses)
    : m_standard(standardDiagnoses) {
    m_entries.reserve(standardDiagnoses.size());
    for (const QString& diagnosis : standardDiagnoses) {
        const QString trimmed = diagnosis.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const QString normalized = normalizeForMatch(trimmed);
        m_entries.append({.display = trimmed, .normalized = normalized});
        m_exactLookup.insert(normalized, trimmed);
    }
    loadAliases();
}

void DiagnosisMapper::loadAliases() {
    QHash<QString, QString> standardByNormalized;
    for (const Entry& entry : m_entries) {
        standardByNormalized.insert(entry.normalized, entry.display);
    }

    QFile file(":/diagnosis_aliases.tsv");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    QTextStream stream(&file);
    while (!stream.atEnd()) {
        const QString line = stream.readLine();
        if (line.trimmed().isEmpty() || line.trimmed().startsWith('#')) {
            continue;
        }
        const QStringList parts = line.split('\t');
        if (parts.size() < 2) {
            continue;
        }
        const QString alias = parts.at(0).trimmed();
        const QString target = parts.at(1).trimmed();
        const QString targetNormalized = normalizeForMatch(target);
        const auto targetIt = standardByNormalized.constFind(targetNormalized);
        if (targetIt == standardByNormalized.constEnd() || alias.isEmpty()) {
            continue;
        }
        const QString aliasNormalized = normalizeForMatch(alias);
        if (aliasNormalized.isEmpty() || m_exactLookup.contains(aliasNormalized)) {
            continue;
        }
        const QString& display = targetIt.value();
        m_exactLookup.insert(aliasNormalized, display);
        m_aliasEntries.append({.display = display, .normalized = aliasNormalized});
    }
}

QString DiagnosisMapper::mapPhrase(const QString& phrase) const {
    static const QRegularExpression listMarker("^\\s*(?:[-*•]+|\\d+[.)])\\s*");
    QString cleaned = phrase.simplified();
    cleaned.remove(listMarker);
    cleaned = cleaned.trimmed();
    if (cleaned.isEmpty()) {
        return {};
    }

    const QString normalized = normalizeForMatch(cleaned);
    if (normalized.isEmpty()) {
        return {};
    }

    const auto exactIt = m_exactLookup.constFind(normalized);
    if (exactIt != m_exactLookup.constEnd()) {
        return exactIt.value();
    }

    if (normalized.size() < 3) {
        return {};
    }

    double bestScore = 0.0;
    QString bestTarget;
    double secondScore = 0.0;
    QString secondTarget;

    const QStringList queryTokens = tokenize(normalized);
    const auto consider = [&](const Entry& entry) {
        if (entry.normalized.isEmpty()) {
            return;
        }
        const int maxLength = std::max(static_cast<int>(normalized.size()),
                                       static_cast<int>(entry.normalized.size()));
        const double editScore =
            1.0 - (static_cast<double>(editDistance(normalized, entry.normalized)) /
                   static_cast<double>(maxLength));
        const double diceScore = tokenDice(queryTokens, tokenize(entry.normalized));
        const double score = std::max(editScore, diceScore);
        if (score > bestScore) {
            if (entry.display != bestTarget) {
                secondScore = bestScore;
                secondTarget = bestTarget;
            }
            bestScore = score;
            bestTarget = entry.display;
        } else if (entry.display != bestTarget && score > secondScore) {
            secondScore = score;
            secondTarget = entry.display;
        }
    };

    for (const Entry& entry : m_entries) {
        consider(entry);
    }
    for (const Entry& entry : m_aliasEntries) {
        consider(entry);
    }

    if (bestScore < 0.80 || bestTarget.isEmpty()) {
        return {};
    }
    if (!secondTarget.isEmpty() && secondTarget != bestTarget && secondScore >= 0.78 &&
        secondScore >= bestScore - 0.02) {
        return {};
    }
    return bestTarget;
}

QStringList DiagnosisMapper::mapToStandard(const QString& rawText, QStringList* unmapped) const {
    QStringList mapped;
    const auto addUnique = [&](const QString& value) {
        if (!value.isEmpty() && !mapped.contains(value)) {
            mapped.append(value);
        }
    };

    const QString trimmed = rawText.trimmed();
    if (trimmed.isEmpty()) {
        return mapped;
    }

    const QString normalizedWhole = normalizeForMatch(trimmed);
    const auto wholeExact = m_exactLookup.constFind(normalizedWhole);
    if (wholeExact != m_exactLookup.constEnd()) {
        addUnique(wholeExact.value());
        return mapped;
    }

    for (const QString& phrase : splitDiagnosisPhrases(trimmed)) {
        const QString target = mapPhrase(phrase);
        if (!target.isEmpty()) {
            addUnique(target);
        } else if (unmapped != nullptr && !phrase.trimmed().isEmpty()) {
            unmapped->append(phrase.trimmed());
        }
    }
    return mapped;
}

QStringList splitDiagnosisPhrases(const QString& raw) {
    QStringList phrases;
    static const QRegularExpression separators(R"([,;\n]|\s\+\s)");
    const QStringList parts = raw.split(separators, Qt::SkipEmptyParts);
    for (const QString& part : parts) {
        const QString trimmed = part.trimmed();
        if (!trimmed.isEmpty()) {
            phrases.append(trimmed);
        }
    }
    return phrases;
}

QString parseAgeToCategory(const QString& raw) { return parseAgeDetailed(raw).category; }

QString parseSexValue(const QString& raw) {
    const QString compact = compactNormalized(raw);
    if (compact == "m" || compact == "male" || compact == "masc" || compact == "man" ||
        compact == "boy") {
        return QStringLiteral("Male");
    }
    if (compact == "f" || compact == "female" || compact == "fem" || compact == "woman" ||
        compact == "girl") {
        return QStringLiteral("Female");
    }
    return {};
}

QString parseAttendanceValue(const QString& raw) {
    const QString normalized = normalizeForMatch(raw);
    static const QSet<QString> yesValues = {
        "yes", "y", "new", "new case", "new patient", "new visit", "first visit", "newv",
    };
    static const QSet<QString> noValues = {
        "no",  "n",        "re attendance", "reattendance", "re att", "reatt", "repeat",
        "old", "old case", "follow up",     "followup",     "return", "rv",    "r",
    };
    if (yesValues.contains(normalized)) {
        return QStringLiteral("YES");
    }
    if (noValues.contains(normalized)) {
        return QStringLiteral("NO");
    }
    return {};
}
