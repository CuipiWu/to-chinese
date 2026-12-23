#include "clipboard/ClipboardWatcher.h"

#include <QClipboard>
#include <QCursor>
#include <QGuiApplication>
#include <QRegularExpression>

namespace tochinese {

ClipboardWatcher::ClipboardWatcher(QObject* parent)
    : QObject(parent) {
    m_debounceTimer.setSingleShot(true);
    connect(&m_debounceTimer, &QTimer::timeout, this, &ClipboardWatcher::processPendingText);

    if (QClipboard* cb = QGuiApplication::clipboard()) {
        connect(cb, &QClipboard::dataChanged, this, &ClipboardWatcher::onClipboardDataChanged);
        connect(cb, &QClipboard::selectionChanged, this, &ClipboardWatcher::onSelectionChanged);
    }
}

void ClipboardWatcher::applyConfig(const ClipboardConfig& config) {
    m_config = config;
}

void ClipboardWatcher::ignoreNextClipboardText(const QString& text) {
    m_ignoredText = text.trimmed();
    m_ignoreTimer.restart();
}

void ClipboardWatcher::onClipboardDataChanged() {
    if (!m_config.autoTranslateOnCopy) {
        return;
    }
    QClipboard* cb = QGuiApplication::clipboard();
    if (!cb) {
        return;
    }
    const QString text = cb->text(QClipboard::Clipboard).trimmed();
    if (text.isEmpty()) {
        return;
    }
    if (!m_ignoredText.isEmpty() && m_ignoreTimer.isValid() && m_ignoreTimer.elapsed() < 2500 &&
        text == m_ignoredText) {
        return;
    }
    m_pendingText = text;
    m_debounceTimer.start(120);
}

void ClipboardWatcher::onSelectionChanged() {
    if (!m_config.autoTranslateOnSelection) {
        return;
    }
    QClipboard* cb = QGuiApplication::clipboard();
    if (!cb || !cb->supportsSelection()) {
        return;
    }
    const QString text = cb->text(QClipboard::Selection).trimmed();
    if (text.isEmpty()) {
        return;
    }
    m_pendingText = text;
    m_debounceTimer.start(m_config.debounceMs);
}

bool ClipboardWatcher::shouldTranslateEnglish(const QString& text, int maxLength) {
    if (text.size() < 2 || text.size() > maxLength) {
        return false;
    }

    // Skip pure URLs or absolute file paths
    static const QRegularExpression urlOrPathRe(
        QStringLiteral(R"(^(https?://\S+|ftp://\S+|/\S+)$)"),
        QRegularExpression::CaseInsensitiveOption);
    if (urlOrPathRe.match(text).hasMatch()) {
        return false;
    }

    int latinLetters = 0;
    int cjkChars = 0;
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if ((u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z')) {
            ++latinLetters;
        } else if (u >= 0x4E00 && u <= 0x9FFF) {
            ++cjkChars;
        }
    }

    // Must contain at least 2 English letters and not already be predominantly Chinese.
    if (latinLetters < 2) {
        return false;
    }
    if (cjkChars > latinLetters) {
        return false;
    }
    return true;
}

void ClipboardWatcher::processPendingText() {
    const QString text = m_pendingText;
    m_pendingText.clear();

    if (text.isEmpty() || text == m_lastTriggeredText) {
        return;
    }
    if (!shouldTranslateEnglish(text, m_config.maxLength)) {
        return;
    }

    m_lastTriggeredText = text;
    emit englishTextCopied(text, QCursor::pos());
}

} // namespace tochinese
