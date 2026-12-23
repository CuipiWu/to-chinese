#include "ocr/TextCleaner.h"

#include <QRegularExpression>
#include <QStringList>

namespace tochinese {

static bool looksLikeCodeOrListLine(const QString& line) {
    if (line.startsWith(QStringLiteral("  ")) || line.startsWith(QLatin1Char('\t'))) {
        return true;
    }
    static const QRegularExpression listPrefix(QStringLiteral(R"(^\s*([-*•+]|\d+[.)]|#|//|/\*|\$|>>>))"));
    if (listPrefix.match(line).hasMatch()) {
        return true;
    }
    const QString t = line.trimmed();
    if (t.endsWith(QLatin1Char(';')) || t.endsWith(QLatin1Char('{')) ||
        t.endsWith(QLatin1Char('}')) || t.endsWith(QLatin1Char(':'))) {
        return true;
    }
    return false;
}

QString TextCleaner::cleanOcrEnglish(const QString& raw) {
    QString text = raw;
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    text.remove(QLatin1Char('\f'));

    const QStringList lines = text.split(QLatin1Char('\n'));
    QString result;
    result.reserve(text.size());

    bool prevWasEmpty = true;
    bool prevEndedWithHardBreak = true;

    for (int i = 0; i < lines.size(); ++i) {
        const QString rawLine = lines.at(i);
        const QString trimmed = rawLine.trimmed();

        if (trimmed.isEmpty()) {
            if (!result.isEmpty() && !result.endsWith(QStringLiteral("\n\n"))) {
                result.append(QStringLiteral("\n\n"));
            }
            prevWasEmpty = true;
            prevEndedWithHardBreak = true;
            continue;
        }

        const bool isCodeOrList = looksLikeCodeOrListLine(rawLine);

        if (prevWasEmpty) {
            result.append(isCodeOrList ? rawLine : trimmed);
        } else if (prevEndedWithHardBreak || isCodeOrList) {
            result.append(QLatin1Char('\n'));
            result.append(isCodeOrList ? rawLine : trimmed);
        } else if (result.endsWith(QLatin1Char('-')) && result.size() >= 2 &&
                   result.at(result.size() - 2).isLetter() && trimmed.at(0).isLower()) {
            // Re-join hyphenated word split across lines (common in PDFs).
            result.chop(1);
            result.append(trimmed);
        } else {
            result.append(QLatin1Char(' '));
            result.append(trimmed);
        }

        prevWasEmpty = false;
        const QChar lastChar = trimmed.at(trimmed.size() - 1);
        prevEndedWithHardBreak = isCodeOrList ||
                                 lastChar == QLatin1Char('.') ||
                                 lastChar == QLatin1Char('!') ||
                                 lastChar == QLatin1Char('?') ||
                                 lastChar == QLatin1Char(':');
    }

    return result.trimmed();
}

} // namespace tochinese
