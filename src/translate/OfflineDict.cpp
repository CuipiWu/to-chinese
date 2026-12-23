#include "translate/OfflineDict.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QTextStream>

namespace tochinese {

QString OfflineDict::resolveDictPath(const QString& configuredPath) {
    if (!configuredPath.isEmpty() && QFileInfo::exists(configuredPath)) {
        return configuredPath;
    }

    const QString installed = QStringLiteral(TO_CHINESE_DATA_DIR "/dict/en_zh_core.tsv");
    if (QFileInfo::exists(installed)) {
        return installed;
    }

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString devPath = QDir(appDir).filePath(QStringLiteral("../assets/dict/en_zh_core.tsv"));
    if (QFileInfo::exists(devPath)) {
        return QDir(devPath).canonicalPath();
    }

    const QString cwdPath = QDir::current().filePath(QStringLiteral("assets/dict/en_zh_core.tsv"));
    if (QFileInfo::exists(cwdPath)) {
        return cwdPath;
    }

    return {};
}

QHash<QString, QString> OfflineDict::loadDictMap(const QString& path) {
    QHash<QString, QString> map;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return map;
    }
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        const int tab = line.indexOf(QLatin1Char('\t'));
        if (tab <= 0) {
            continue;
        }
        const QString en = line.left(tab).trimmed().toLower();
        const QString zh = line.mid(tab + 1).trimmed();
        if (!en.isEmpty() && !zh.isEmpty()) {
            map.insert(en, zh);
        }
    }
    return map;
}

QString OfflineDict::lookupWordWithStemming(const QHash<QString, QString>& dict, const QString& rawWord) {
    const QString w = rawWord.toLower();
    auto it = dict.constFind(w);
    if (it != dict.constEnd()) {
        return it.value();
    }

    // Simple English morphological normalization
    if (w.size() > 4 && w.endsWith(QStringLiteral("ies"))) {
        it = dict.constFind(w.left(w.size() - 3) + QLatin1Char('y'));
        if (it != dict.constEnd()) return it.value();
    }
    if (w.size() > 4 && w.endsWith(QStringLiteral("ied"))) {
        it = dict.constFind(w.left(w.size() - 3) + QLatin1Char('y'));
        if (it != dict.constEnd()) return it.value();
    }
    if (w.size() > 4 && w.endsWith(QStringLiteral("es"))) {
        it = dict.constFind(w.left(w.size() - 2));
        if (it != dict.constEnd()) return it.value();
    }
    if (w.size() > 3 && w.endsWith(QLatin1Char('s'))) {
        it = dict.constFind(w.left(w.size() - 1));
        if (it != dict.constEnd()) return it.value();
    }
    if (w.size() > 4 && w.endsWith(QStringLiteral("ed"))) {
        it = dict.constFind(w.left(w.size() - 2));
        if (it != dict.constEnd()) return it.value();
        it = dict.constFind(w.left(w.size() - 1)); // e.g., created -> create
        if (it != dict.constEnd()) return it.value();
    }
    if (w.size() > 5 && w.endsWith(QStringLiteral("ing"))) {
        it = dict.constFind(w.left(w.size() - 3));
        if (it != dict.constEnd()) return it.value();
        it = dict.constFind(w.left(w.size() - 3) + QLatin1Char('e')); // e.g., using -> use
        if (it != dict.constEnd()) return it.value();
    }
    return {};
}

QString OfflineDict::translateOffline(const QString& englishText, const QString& configuredPath) {
    const QString path = resolveDictPath(configuredPath);
    if (path.isEmpty()) {
        return {};
    }

    // Loaded locally on the stack and destroyed immediately upon return -> 0 idle RAM.
    const QHash<QString, QString> dict = loadDictMap(path);
    if (dict.isEmpty()) {
        return {};
    }

    const QString normalized = englishText.trimmed().simplified().toLower();
    if (dict.contains(normalized)) {
        return dict.value(normalized);
    }

    // Extract unique words in order of appearance and provide concise offline glosses
    static const QRegularExpression wordRe(QStringLiteral(R"([A-Za-z][A-Za-z0-9_-]{1,})"));
    QRegularExpressionMatchIterator it = wordRe.globalMatch(englishText);

    QStringList lines;
    QSet<QString> seen;
    while (it.hasNext()) {
        const QString token = it.next().captured(0);
        const QString lower = token.toLower();
        if (seen.contains(lower)) {
            continue;
        }
        seen.insert(lower);
        const QString zh = lookupWordWithStemming(dict, lower);
        if (!zh.isEmpty()) {
            lines.append(QStringLiteral("• %1: %2").arg(token, zh));
            if (lines.size() >= 18) {
                break;
            }
        }
    }

    if (lines.isEmpty()) {
        return {};
    }

    return QStringLiteral("【离线词典兜底（当前无网络或在线接口不可用）】\n") + lines.join(QLatin1Char('\n'));
}

} // namespace tochinese
