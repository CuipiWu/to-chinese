#pragma once

#include "config/AppConfig.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPoint>
#include <QString>
#include <QTimer>

namespace tochinese {

class ClipboardWatcher : public QObject {
    Q_OBJECT

public:
    explicit ClipboardWatcher(QObject* parent = nullptr);

    void applyConfig(const ClipboardConfig& config);

    // Prevents self-triggered translation when user clicks "Copy Translation" in our popup.
    void ignoreNextClipboardText(const QString& text);

signals:
    void englishTextCopied(const QString& text, const QPoint& cursorPos);

private slots:
    void onClipboardDataChanged();
    void onSelectionChanged();
    void processPendingText();

private:
    static bool shouldTranslateEnglish(const QString& text, int maxLength);

    ClipboardConfig m_config;
    QTimer m_debounceTimer;
    QString m_pendingText;
    QString m_lastTriggeredText;
    QString m_ignoredText;
    QElapsedTimer m_ignoreTimer;
};

} // namespace tochinese
