#include "config/ConfigManager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextStream>

namespace tochinese {

ConfigManager::ConfigManager() = default;

QString ConfigManager::configDirPath() const {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return QDir(base).filePath(QStringLiteral("to-chinese"));
}

QString ConfigManager::configFilePath() const {
    return QDir(configDirPath()).filePath(QStringLiteral("config.toml"));
}

void ConfigManager::ensureDefaultConfigExists() const {
    const QString path = configFilePath();
    if (QFileInfo::exists(path)) {
        return;
    }
    AppConfig defaults;
    defaults.autostart = isAutostartEnabled();
    save(defaults);
}

QString ConfigManager::stripInlineComment(const QString& value) {
    bool inDoubleQuotes = false;
    bool inSingleQuotes = false;
    bool escaped = false;
    for (int i = 0; i < value.size(); ++i) {
        const QChar c = value.at(i);
        if (escaped) {
            escaped = false;
            continue;
        }
        if (c == QLatin1Char('\\') && inDoubleQuotes) {
            escaped = true;
            continue;
        }
        if (c == QLatin1Char('"') && !inSingleQuotes) {
            inDoubleQuotes = !inDoubleQuotes;
        } else if (c == QLatin1Char('\'') && !inDoubleQuotes) {
            inSingleQuotes = !inSingleQuotes;
        } else if (c == QLatin1Char('#') && !inDoubleQuotes && !inSingleQuotes) {
            return value.left(i).trimmed();
        }
    }
    return value.trimmed();
}

QString ConfigManager::unquote(const QString& raw) {
    const QString s = raw.trimmed();
    if (s.size() >= 2 && s.startsWith(QLatin1Char('"')) && s.endsWith(QLatin1Char('"'))) {
        QString out;
        out.reserve(s.size() - 2);
        for (int i = 1; i < s.size() - 1; ++i) {
            if (s[i] == QLatin1Char('\\') && i + 1 < s.size() - 1) {
                ++i;
                switch (s[i].toLatin1()) {
                case 'n': out.append(QLatin1Char('\n')); break;
                case 't': out.append(QLatin1Char('\t')); break;
                case 'r': out.append(QLatin1Char('\r')); break;
                case '"': out.append(QLatin1Char('"')); break;
                case '\\': out.append(QLatin1Char('\\')); break;
                default: out.append(s[i]); break;
                }
            } else {
                out.append(s[i]);
            }
        }
        return out;
    }
    if (s.size() >= 2 && s.startsWith(QLatin1Char('\'')) && s.endsWith(QLatin1Char('\''))) {
        return s.mid(1, s.size() - 2);
    }
    return s;
}

QString ConfigManager::escapeTomlString(const QString& value) {
    QString out;
    out.reserve(value.size() + 2);
    out.append(QLatin1Char('"'));
    for (const QChar c : value) {
        if (c == QLatin1Char('\\')) {
            out.append(QStringLiteral("\\\\"));
        } else if (c == QLatin1Char('"')) {
            out.append(QStringLiteral("\\\""));
        } else if (c == QLatin1Char('\n')) {
            out.append(QStringLiteral("\\n"));
        } else if (c == QLatin1Char('\r')) {
            out.append(QStringLiteral("\\r"));
        } else if (c == QLatin1Char('\t')) {
            out.append(QStringLiteral("\\t"));
        } else {
            out.append(c);
        }
    }
    out.append(QLatin1Char('"'));
    return out;
}

QStringList ConfigManager::parseStringArray(const QString& raw) {
    QString s = raw.trimmed();
    if (s.startsWith(QLatin1Char('[')) && s.endsWith(QLatin1Char(']'))) {
        s = s.mid(1, s.size() - 2).trimmed();
    }
    QStringList result;
    QString current;
    bool inQuotes = false;
    QChar quoteChar;
    for (int i = 0; i < s.size(); ++i) {
        const QChar c = s.at(i);
        if (!inQuotes && (c == QLatin1Char('"') || c == QLatin1Char('\''))) {
            inQuotes = true;
            quoteChar = c;
            current.append(c);
        } else if (inQuotes && c == quoteChar && (i == 0 || s.at(i - 1) != QLatin1Char('\\'))) {
            inQuotes = false;
            current.append(c);
        } else if (!inQuotes && c == QLatin1Char(',')) {
            const QString item = unquote(current);
            if (!item.isEmpty()) {
                result.append(item);
            }
            current.clear();
        } else {
            current.append(c);
        }
    }
    const QString last = unquote(current);
    if (!last.isEmpty()) {
        result.append(last);
    }
    return result;
}

QString ConfigManager::formatStringArray(const QStringList& list) {
    QStringList quoted;
    quoted.reserve(list.size());
    for (const QString& item : list) {
        quoted.append(escapeTomlString(item));
    }
    return QStringLiteral("[") + quoted.join(QStringLiteral(", ")) + QStringLiteral("]");
}

bool ConfigManager::load(AppConfig& outConfig) const {
    outConfig = AppConfig{};
    outConfig.autostart = isAutostartEnabled();

    QFile file(configFilePath());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return false;
    }

    QTextStream in(&file);
    QString section;
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            section = line.mid(1, line.size() - 2).trimmed();
            continue;
        }

        const int eqIdx = line.indexOf(QLatin1Char('='));
        if (eqIdx <= 0) {
            continue;
        }

        const QString key = line.left(eqIdx).trimmed();
        const QString val = stripInlineComment(line.mid(eqIdx + 1));

        auto asBool = [](const QString& v, bool fallback) {
            const QString lower = v.toLower();
            if (lower == QStringLiteral("true")) return true;
            if (lower == QStringLiteral("false")) return false;
            return fallback;
        };

        if (section.isEmpty() || section == QStringLiteral("general")) {
            if (key == QStringLiteral("autostart")) {
                outConfig.autostart = asBool(val, outConfig.autostart);
            }
        } else if (section == QStringLiteral("ui")) {
            if (key == QStringLiteral("theme")) outConfig.ui.theme = unquote(val);
            else if (key == QStringLiteral("font_size")) outConfig.ui.fontSize = qBound(9, val.toInt(), 28);
            else if (key == QStringLiteral("opacity")) outConfig.ui.opacity = qBound(0.45, val.toDouble(), 1.0);
            else if (key == QStringLiteral("popup_width")) outConfig.ui.popupWidth = qBound(300, val.toInt(), 900);
            else if (key == QStringLiteral("popup_height")) outConfig.ui.popupHeight = qBound(220, val.toInt(), 750);
            else if (key == QStringLiteral("auto_close_on_focus_loss"))
                outConfig.ui.autoCloseOnFocusLoss = asBool(val, outConfig.ui.autoCloseOnFocusLoss);
        } else if (section == QStringLiteral("clipboard")) {
            if (key == QStringLiteral("auto_translate_on_copy"))
                outConfig.clipboard.autoTranslateOnCopy = asBool(val, outConfig.clipboard.autoTranslateOnCopy);
            else if (key == QStringLiteral("auto_translate_on_selection"))
                outConfig.clipboard.autoTranslateOnSelection = asBool(val, outConfig.clipboard.autoTranslateOnSelection);
            else if (key == QStringLiteral("debounce_ms"))
                outConfig.clipboard.debounceMs = qBound(100, val.toInt(), 2000);
            else if (key == QStringLiteral("max_length"))
                outConfig.clipboard.maxLength = qBound(200, val.toInt(), 10000);
        } else if (section == QStringLiteral("ocr")) {
            if (key == QStringLiteral("tesseract_path")) outConfig.ocr.tesseractPath = unquote(val);
            else if (key == QStringLiteral("language")) outConfig.ocr.language = unquote(val);
            else if (key == QStringLiteral("tessdata_dir")) outConfig.ocr.tessdataDir = unquote(val);
            else if (key == QStringLiteral("psm")) outConfig.ocr.psm = qBound(3, val.toInt(), 13);
            else if (key == QStringLiteral("auto_invert_dark"))
                outConfig.ocr.autoInvertDark = asBool(val, outConfig.ocr.autoInvertDark);
            else if (key == QStringLiteral("upscale_small_image"))
                outConfig.ocr.upscaleSmallImage = asBool(val, outConfig.ocr.upscaleSmallImage);
        } else if (section == QStringLiteral("translate")) {
            if (key == QStringLiteral("preferred_engine")) outConfig.translate.preferredEngine = unquote(val);
            else if (key == QStringLiteral("fallback_order")) {
                const QStringList parsed = parseStringArray(val);
                if (!parsed.isEmpty()) outConfig.translate.fallbackOrder = parsed;
            } else if (key == QStringLiteral("network_timeout_ms")) {
                outConfig.translate.networkTimeoutMs = qBound(2000, val.toInt(), 60000);
            }
        } else if (section == QStringLiteral("translate.youdao")) {
            if (key == QStringLiteral("enabled")) outConfig.translate.youdao.enabled = asBool(val, true);
            else if (key == QStringLiteral("api_url")) outConfig.translate.youdao.apiUrl = unquote(val);
            else if (key == QStringLiteral("app_key")) outConfig.translate.youdao.appKey = unquote(val);
            else if (key == QStringLiteral("app_secret")) outConfig.translate.youdao.appSecret = unquote(val);
            else if (key == QStringLiteral("timeout_ms"))
                outConfig.translate.youdao.timeoutMs = qBound(2000, val.toInt(), 60000);
        } else if (section == QStringLiteral("translate.glm")) {
            if (key == QStringLiteral("enabled")) outConfig.translate.glm.enabled = asBool(val, true);
            else if (key == QStringLiteral("api_url")) outConfig.translate.glm.apiUrl = unquote(val);
            else if (key == QStringLiteral("model")) outConfig.translate.glm.model = unquote(val);
            else if (key == QStringLiteral("api_key")) outConfig.translate.glm.apiKey = unquote(val);
            else if (key == QStringLiteral("disable_thinking"))
                outConfig.translate.glm.disableThinking = asBool(val, true);
            else if (key == QStringLiteral("stream")) outConfig.translate.glm.stream = asBool(val, true);
            else if (key == QStringLiteral("timeout_ms"))
                outConfig.translate.glm.timeoutMs = qBound(3000, val.toInt(), 60000);
        } else if (section == QStringLiteral("translate.local_llm")) {
            if (key == QStringLiteral("enabled")) outConfig.translate.localLlm.enabled = asBool(val, false);
            else if (key == QStringLiteral("api_url")) outConfig.translate.localLlm.apiUrl = unquote(val);
            else if (key == QStringLiteral("model")) outConfig.translate.localLlm.model = unquote(val);
            else if (key == QStringLiteral("api_key")) outConfig.translate.localLlm.apiKey = unquote(val);
            else if (key == QStringLiteral("timeout_ms"))
                outConfig.translate.localLlm.timeoutMs = qBound(3000, val.toInt(), 90000);
        } else if (section == QStringLiteral("translate.offline")) {
            if (key == QStringLiteral("dict_path")) outConfig.translate.offline.dictPath = unquote(val);
            else if (key == QStringLiteral("custom_command")) outConfig.translate.offline.customCommand = unquote(val);
        }
    }

    return true;
}

bool ConfigManager::save(const AppConfig& config) const {
    QDir dir(configDirPath());
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    QSaveFile file(configFilePath());
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    QTextStream out(&file);
    out << "# to-chinese 配置文件 (修改后可在托盘菜单点击「重新加载配置」立即生效)\n\n";

    out << "[general]\n";
    out << "autostart = " << (config.autostart ? "true" : "false") << "\n\n";

    out << "[ui]\n";
    out << "theme = " << escapeTomlString(config.ui.theme) << "  # \"dark\" 或 \"light\"\n";
    out << "font_size = " << config.ui.fontSize << "\n";
    out << "opacity = " << QString::number(config.ui.opacity, 'f', 2) << "\n";
    out << "popup_width = " << config.ui.popupWidth << "\n";
    out << "popup_height = " << config.ui.popupHeight << "\n";
    out << "auto_close_on_focus_loss = " << (config.ui.autoCloseOnFocusLoss ? "true" : "false") << "\n\n";

    out << "[clipboard]\n";
    out << "# 复制英文 (Ctrl+C) 时自动弹出翻译小窗\n";
    out << "auto_translate_on_copy = " << (config.clipboard.autoTranslateOnCopy ? "true" : "false") << "\n";
    out << "# X11 鼠标划词即译 (无需按 Ctrl+C，默认关闭避免误触发)\n";
    out << "auto_translate_on_selection = " << (config.clipboard.autoTranslateOnSelection ? "true" : "false") << "\n";
    out << "debounce_ms = " << config.clipboard.debounceMs << "\n";
    out << "max_length = " << config.clipboard.maxLength << "\n\n";

    out << "[ocr]\n";
    out << "tesseract_path = " << escapeTomlString(config.ocr.tesseractPath) << "\n";
    out << "language = " << escapeTomlString(config.ocr.language) << "\n";
    out << "tessdata_dir = " << escapeTomlString(config.ocr.tessdataDir) << "  # 留空自动查找内置或系统 tessdata\n";
    out << "psm = " << config.ocr.psm << "\n";
    out << "auto_invert_dark = " << (config.ocr.autoInvertDark ? "true" : "false") << "\n";
    out << "upscale_small_image = " << (config.ocr.upscaleSmallImage ? "true" : "false") << "\n\n";

    out << "[translate]\n";
    out << "# \"auto\" 按 fallback_order 自动降级；或指定 \"youdao\" / \"glm\" / \"free_bing\" / \"free_mymemory\" / \"free_google\" / \"local_llm\" / \"offline\"\n";
    out << "preferred_engine = " << escapeTomlString(config.translate.preferredEngine) << "\n";
    out << "fallback_order = " << formatStringArray(config.translate.fallbackOrder) << "\n";
    out << "network_timeout_ms = " << config.translate.networkTimeoutMs << "\n\n";

    out << "[translate.youdao]\n";
    out << "# 有道智云文本翻译 (需填应用ID与应用密钥，留空或未启用则自动跳过)\n";
    out << "enabled = " << (config.translate.youdao.enabled ? "true" : "false") << "\n";
    out << "api_url = " << escapeTomlString(config.translate.youdao.apiUrl) << "\n";
    out << "app_key = " << escapeTomlString(config.translate.youdao.appKey) << "\n";
    out << "app_secret = " << escapeTomlString(config.translate.youdao.appSecret) << "\n";
    out << "timeout_ms = " << config.translate.youdao.timeoutMs << "\n\n";

    out << "[translate.glm]\n";
    out << "# 智谱 GLM-4.7-Flash API (免费文本模型)，也可通过环境变量 BIGMODEL_API_KEY 设置\n";
    out << "enabled = " << (config.translate.glm.enabled ? "true" : "false") << "\n";
    out << "api_url = " << escapeTomlString(config.translate.glm.apiUrl) << "\n";
    out << "model = " << escapeTomlString(config.translate.glm.model) << "\n";
    out << "api_key = " << escapeTomlString(config.translate.glm.apiKey) << "\n";
    out << "disable_thinking = " << (config.translate.glm.disableThinking ? "true" : "false") << "\n";
    out << "stream = " << (config.translate.glm.stream ? "true" : "false") << "\n";
    out << "timeout_ms = " << config.translate.glm.timeoutMs << "\n\n";

    out << "[translate.local_llm]\n";
    out << "# 本机 GPU (如 RTX 4060 运行 Ollama / llama-server) 的离线 OpenAI 兼容接口\n";
    out << "enabled = " << (config.translate.localLlm.enabled ? "true" : "false") << "\n";
    out << "api_url = " << escapeTomlString(config.translate.localLlm.apiUrl) << "\n";
    out << "model = " << escapeTomlString(config.translate.localLlm.model) << "\n";
    out << "api_key = " << escapeTomlString(config.translate.localLlm.apiKey) << "\n";
    out << "timeout_ms = " << config.translate.localLlm.timeoutMs << "\n\n";

    out << "[translate.offline]\n";
    out << "# 纯本地无网兜底：可留空使用内置词典，也可填本地翻译 CLI 命令（从 stdin 读英文，stdout 输出中文）\n";
    out << "dict_path = " << escapeTomlString(config.translate.offline.dictPath) << "\n";
    out << "custom_command = " << escapeTomlString(config.translate.offline.customCommand) << "\n";

    return file.commit();
}

static QString autostartDesktopPath() {
    const QString configBase = QStandardPaths::writableLocation(QStandardPaths::ConfigLocation);
    return QDir(configBase).filePath(QStringLiteral("autostart/to-chinese.desktop"));
}

bool ConfigManager::isAutostartEnabled() {
    return QFileInfo::exists(autostartDesktopPath());
}

bool ConfigManager::setAutostartEnabled(bool enabled) {
    const QString desktopFile = autostartDesktopPath();
    if (!enabled) {
        if (!QFileInfo::exists(desktopFile)) {
            return true;
        }
        return QFile::remove(desktopFile);
    }

    QFileInfo info(desktopFile);
    QDir dir = info.dir();
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    QSaveFile file(desktopFile);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        return false;
    }

    QString execPath = QCoreApplication::applicationFilePath();
    if (execPath.isEmpty()) {
        execPath = QStringLiteral("/usr/bin/to-chinese");
    }

    QTextStream out(&file);
    out << "[Desktop Entry]\n";
    out << "Type=Application\n";
    out << "Name=to-chinese\n";
    out << "Comment=Lightweight English to Chinese OCR & Clipboard Translator\n";
    out << "Exec=" << execPath << "\n";
    out << "Icon=to-chinese\n";
    out << "Terminal=false\n";
    out << "X-GNOME-Autostart-enabled=true\n";
    return file.commit();
}

} // namespace tochinese
