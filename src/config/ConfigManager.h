#pragma once

#include "config/AppConfig.h"

#include <QString>

namespace tochinese {

class ConfigManager {
public:
    ConfigManager();

    QString configFilePath() const;
    QString configDirPath() const;

    bool load(AppConfig& outConfig) const;
    bool save(const AppConfig& config) const;

    // Ensures ~/.config/to-chinese/config.toml exists with default template
    void ensureDefaultConfigExists() const;

    // Manages ~/.config/autostart/to-chinese.desktop
    static bool isAutostartEnabled();
    static bool setAutostartEnabled(bool enabled);

private:
    static QString unquote(const QString& raw);
    static QString escapeTomlString(const QString& value);
    static QStringList parseStringArray(const QString& raw);
    static QString formatStringArray(const QStringList& list);
    static QString stripInlineComment(const QString& value);
};

} // namespace tochinese
