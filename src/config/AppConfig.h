#pragma once

#include <QString>
#include <QStringList>

namespace tochinese {

struct UiConfig {
    QString theme = QStringLiteral("dark"); // "dark" or "light"
    int fontSize = 11;                      // 9 .. 24
    double opacity = 0.94;                  // 0.50 .. 1.00
    int popupWidth = 420;
    int popupHeight = 320;
    bool autoCloseOnFocusLoss = true;
};

struct ClipboardConfig {
    bool autoTranslateOnCopy = true;       // Ctrl+C clipboard watcher
    bool autoTranslateOnSelection = false; // X11 mouse highlight (PRIMARY selection)
    int debounceMs = 300;
    int maxLength = 2000;
};

struct OcrConfig {
    QString tesseractPath = QStringLiteral("tesseract");
    QString language = QStringLiteral("eng");
    QString tessdataDir; // empty => auto-detect bundled /usr/share/to-chinese/tessdata or system
    int psm = 6;         // 6: Assume a single uniform block of text
    bool autoInvertDark = true;
    bool upscaleSmallImage = true;
};

struct GlmConfig {
    bool enabled = true;
    QString apiUrl = QStringLiteral("https://open.bigmodel.cn/api/paas/v4/chat/completions");
    QString model = QStringLiteral("glm-4.7-flash");
    QString apiKey; // Can also be supplied via env BIGMODEL_API_KEY or GLM_API_KEY
    bool disableThinking = true;
    bool stream = true;
    int timeoutMs = 15000;
};

struct YoudaoConfig {
    bool enabled = true;
    QString apiUrl = QStringLiteral("https://openapi.youdao.com/api");
    QString appKey;    // 有道云「应用ID」
    QString appSecret; // 有道云「应用密钥」
    int timeoutMs = 12000;
};

struct LocalLlmConfig {
    bool enabled = false;
    QString apiUrl = QStringLiteral("http://127.0.0.1:11434/v1/chat/completions");
    QString model = QStringLiteral("qwen2.5:3b");
    QString apiKey;
    int timeoutMs = 20000;
};

struct OfflineConfig {
    QString dictPath;       // empty => auto-detect bundled en_zh_core.tsv
    QString customCommand;  // optional offline CLI translator reading stdin and writing stdout
};

struct TranslateConfig {
    // "auto" uses fallbackOrder; or force one of:
    // "youdao", "glm", "free_bing", "free_mymemory", "free_google", "local_llm", "offline"
    QString preferredEngine = QStringLiteral("auto");
    QStringList fallbackOrder = {
        QStringLiteral("youdao"),
        QStringLiteral("glm"),
        QStringLiteral("free_bing"),
        QStringLiteral("free_mymemory"),
        QStringLiteral("free_google"),
        QStringLiteral("local_llm"),
        QStringLiteral("offline")
    };
    int networkTimeoutMs = 10000;
    YoudaoConfig youdao;
    GlmConfig glm;
    LocalLlmConfig localLlm;
    OfflineConfig offline;
};

struct AppConfig {
    bool autostart = false;
    UiConfig ui;
    ClipboardConfig clipboard;
    OcrConfig ocr;
    TranslateConfig translate;
};

} // namespace tochinese
