#pragma once

#include <QHash>
#include <QString>

namespace tochinese {

// Ultra-lightweight on-demand English-to-Chinese offline dictionary fallback.
// Does NOT stay resident in RAM when idle: loads only during offline lookup
// and can be cleared immediately when the popup closes.
class OfflineDict {
public:
    static QString resolveDictPath(const QString& configuredPath);

    // Translates a single word, phrase, or sentence (word-by-word gloss) completely offline.
    // Returns empty string if dictionary file is unavailable or nothing matched.
    static QString translateOffline(const QString& englishText, const QString& configuredPath);

private:
    static QHash<QString, QString> loadDictMap(const QString& path);
    static QString lookupWordWithStemming(const QHash<QString, QString>& dict, const QString& rawWord);
};

} // namespace tochinese
