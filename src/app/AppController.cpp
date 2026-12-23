#include "app/AppController.h"

#include "app/SingleInstanceIpc.h"
#include "capture/ScreenCaptureManager.h"
#include "clipboard/ClipboardWatcher.h"
#include "ocr/OcrEngine.h"
#include "translate/TranslationManager.h"
#include "ui/TranslationPopup.h"
#include "ui/TrayIconManager.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QCursor>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QMessageBox>
#include <QProcess>
#include <QTimer>
#include <QUrl>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace tochinese {

AppController::AppController(bool oneshotMode, QObject* parent)
    : QObject(parent),
      m_oneshotMode(oneshotMode) {
    m_configManager.ensureDefaultConfigExists();
    m_configManager.load(m_config);

    m_captureManager = new ScreenCaptureManager(this);
    m_ocrEngine = new OcrEngine(this);
    m_translator = new TranslationManager(this);

    connect(m_captureManager, &ScreenCaptureManager::captured, this, &AppController::onRegionCaptured);
    connect(m_captureManager, &ScreenCaptureManager::cancelled, this, &AppController::onCaptureCancelled);

    connect(m_ocrEngine, &OcrEngine::finished, this, &AppController::onOcrFinished);
    connect(m_ocrEngine, &OcrEngine::failed, this, &AppController::onOcrFailed);

    connect(m_translator, &TranslationManager::statusChanged, this, [this](const QString& status) {
        if (m_popup) {
            m_popup->setStatusBadge(status);
        }
    });
    connect(m_translator, &TranslationManager::partialResult, this,
            [this](const QString& partial, const QString& engineName) {
                if (m_popup) {
                    m_popup->setStatusBadge(engineName + QStringLiteral(" · 生成中"));
                    m_popup->setTranslatedText(partial);
                }
            });
    connect(m_translator, &TranslationManager::finished, this, [this](const TranslateResult& res) {
        if (m_popup) {
            m_popup->setStatusBadge(res.engineDisplayName);
            m_popup->setTranslatedText(res.translatedText);
        }
    });
    connect(m_translator, &TranslationManager::failed, this, [this](const QString& err) {
        if (m_popup) {
            m_popup->setErrorMessage(err);
        }
    });
}

AppController::~AppController() = default;

bool AppController::startDaemon() {
    m_ipc = new SingleInstanceIpc(this);
    if (!m_ipc->startServer()) {
        return false;
    }
    connect(m_ipc, &SingleInstanceIpc::commandReceived, this, &AppController::onIpcCommand);

    m_clipboardWatcher = new ClipboardWatcher(this);
    m_clipboardWatcher->applyConfig(m_config.clipboard);
    connect(m_clipboardWatcher, &ClipboardWatcher::englishTextCopied, this,
            [this](const QString& text, const QPoint& cursorPos) {
                if (m_captureManager->isCapturing()) {
                    return;
                }
                triggerTextTranslate(text, cursorPos);
            });

    m_tray = new TrayIconManager(this);
    m_tray->syncFromConfig(m_config);
    connect(m_tray, &TrayIconManager::captureRequested, this, &AppController::triggerCapture);
    connect(m_tray, &TrayIconManager::toggleCopyAutoTranslate, this, [this](bool enabled) {
        m_config.clipboard.autoTranslateOnCopy = enabled;
        m_clipboardWatcher->applyConfig(m_config.clipboard);
        saveConfigAndSync();
    });
    connect(m_tray, &TrayIconManager::toggleSelectionAutoTranslate, this, [this](bool enabled) {
        m_config.clipboard.autoTranslateOnSelection = enabled;
        m_clipboardWatcher->applyConfig(m_config.clipboard);
        saveConfigAndSync();
    });
    connect(m_tray, &TrayIconManager::preferredEngineSelected, this, [this](const QString& engineId) {
        m_config.translate.preferredEngine = engineId;
        saveConfigAndSync();
    });
    connect(m_tray, &TrayIconManager::themeSelected, this, [this](const QString& theme) {
        m_config.ui.theme = theme;
        saveConfigAndSync();
    });
    connect(m_tray, &TrayIconManager::toggleAutostart, this, [this](bool enabled) {
        if (ConfigManager::setAutostartEnabled(enabled)) {
            m_config.autostart = enabled;
            saveConfigAndSync();
        } else if (m_tray) {
            m_tray->syncFromConfig(m_config);
            m_tray->showNotification(QStringLiteral("to-chinese"), QStringLiteral("更新开机自启失败"));
        }
    });
    connect(m_tray, &TrayIconManager::openConfigRequested, this, &AppController::openConfigFile);
    connect(m_tray, &TrayIconManager::reloadConfigRequested, this, &AppController::reloadConfig);
    connect(m_tray, &TrayIconManager::setupShortcutRequested, this, &AppController::setupGnomeShortcut);
    connect(m_tray, &TrayIconManager::quitRequested, qApp, &QCoreApplication::quit);

    m_tray->show();
    return true;
}

void AppController::onIpcCommand(const QString& command) {
    if (command == QStringLiteral("CAPTURE")) {
        triggerCapture();
    } else if (command.startsWith(QStringLiteral("TEXT:"))) {
        const QString text = command.mid(5).trimmed();
        if (!text.isEmpty()) {
            triggerTextTranslate(text, QCursor::pos());
        }
    }
}

void AppController::triggerCapture() {
    // Close existing popup before grabbing screen so the popup itself is not captured.
    if (m_popup) {
        m_popup->hide();
        m_popup->close();
    }
    m_ocrEngine->cancel();
    m_translator->cancel();

    // Small delay allows X11 compositor to repaint without the closed popup.
    QTimer::singleShot(40, this, [this]() {
        m_captureManager->startCapture();
    });
}

void AppController::triggerTextTranslate(const QString& englishText, const QPoint& anchorPos) {
    m_ocrEngine->cancel();
    TranslationPopup* popup = ensurePopupAt(anchorPos);
    popup->setSourceText(englishText);
    popup->setLoadingMessage(QStringLiteral("正在翻译..."));
    m_translator->translate(englishText, m_config.translate);
}

TranslationPopup* AppController::ensurePopupAt(const QPoint& anchorPos) {
    if (!m_popup) {
        m_popup = new TranslationPopup(m_config.ui);
        connect(m_popup, &TranslationPopup::copyTranslationRequested, this, [this](const QString& text) {
            if (m_clipboardWatcher) {
                m_clipboardWatcher->ignoreNextClipboardText(text);
            }
            if (QClipboard* cb = QGuiApplication::clipboard()) {
                cb->setText(text, QClipboard::Clipboard);
            }
        });
        connect(m_popup, &TranslationPopup::retranslateRequested, this, [this](const QString& editedText) {
            if (m_popup) {
                m_popup->setLoadingMessage(QStringLiteral("正在重新翻译..."));
            }
            m_translator->translate(editedText, m_config.translate);
        });
        connect(m_popup, &TranslationPopup::uiConfigChanged, this, [this](const UiConfig& updated) {
            m_config.ui = updated;
            saveConfigAndSync();
        });
        connect(m_popup, &TranslationPopup::popupClosed, this, &AppController::onPopupClosed);
    }

    m_popup->positionNear(anchorPos);
    m_popup->show();
    m_popup->raise();
    m_popup->activateWindow();
    return m_popup;
}

void AppController::onRegionCaptured(const QImage& croppedImage, const QPoint& anchorPos) {
    TranslationPopup* popup = ensurePopupAt(anchorPos);
    popup->setSourceText(QString());
    popup->setLoadingMessage(QStringLiteral("正在离线识别屏幕文字 (OCR)..."));
    m_ocrEngine->recognize(croppedImage, m_config.ocr);
}

void AppController::onCaptureCancelled() {
    if (m_oneshotMode) {
        qApp->quit();
        return;
    }
    QTimer::singleShot(200, this, &AppController::trimIdleMemory);
}

void AppController::onOcrFinished(const QString& recognizedEnglish) {
    if (!m_popup) {
        return;
    }
    m_popup->setSourceText(recognizedEnglish);
    m_popup->setLoadingMessage(QStringLiteral("识别完成，正在翻译..."));
    m_translator->translate(recognizedEnglish, m_config.translate);
}

void AppController::onOcrFailed(const QString& errorMessage) {
    if (m_popup) {
        m_popup->setErrorMessage(errorMessage);
    }
}

void AppController::onPopupClosed() {
    m_ocrEngine->cancel();
    m_translator->cancel();
    if (m_oneshotMode) {
        qApp->quit();
        return;
    }
    // Reclaim network caches and glibc heap arenas shortly after popup is destroyed.
    QTimer::singleShot(300, this, &AppController::trimIdleMemory);
}

void AppController::trimIdleMemory() {
    if (m_popup || m_captureManager->isCapturing()) {
        return;
    }
    m_translator->releaseIdleResources();
#if defined(__GLIBC__)
    ::malloc_trim(0);
#endif
}

void AppController::saveConfigAndSync() {
    m_configManager.save(m_config);
    if (m_tray) {
        m_tray->syncFromConfig(m_config);
    }
}

void AppController::openConfigFile() {
    m_configManager.ensureDefaultConfigExists();
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_configManager.configFilePath()));
}

void AppController::reloadConfig() {
    if (m_configManager.load(m_config)) {
        if (m_clipboardWatcher) {
            m_clipboardWatcher->applyConfig(m_config.clipboard);
        }
        if (m_tray) {
            m_tray->syncFromConfig(m_config);
            m_tray->showNotification(QStringLiteral("to-chinese"), QStringLiteral("配置已重新加载"));
        }
    }
}

void AppController::setupGnomeShortcut() {
    QString scriptPath = QStringLiteral(TO_CHINESE_DATA_DIR "/scripts/setup-gnome-shortcut.sh");
    if (!QFileInfo::exists(scriptPath)) {
        const QString devPath = QDir(QCoreApplication::applicationDirPath())
                                    .filePath(QStringLiteral("../scripts/setup-gnome-shortcut.sh"));
        if (QFileInfo::exists(devPath)) {
            scriptPath = QDir(devPath).canonicalPath();
        }
    }

    if (QFileInfo::exists(scriptPath)) {
        const int rc = QProcess::execute(QStringLiteral("/bin/bash"),
                                         {scriptPath, QStringLiteral("<Alt>q")});
        if (rc == 0) {
            if (m_tray) {
                m_tray->showNotification(
                    QStringLiteral("快捷键已绑定"),
                    QStringLiteral("已为 GNOME 绑定 Alt+Q -> to-chinese --capture"));
            }
            return;
        }
    }

    QMessageBox::information(
        nullptr,
        QStringLiteral("绑定 GNOME 系统快捷键"),
        QStringLiteral("请在 Ubuntu 设置 -> 键盘 -> 键盘快捷键 -> 自定义快捷键 中添加：\n\n"
                       "名称：to-chinese 框选翻译\n"
                       "命令：%1 --capture\n"
                       "快捷键：Alt+Q（或你喜欢的任意组合）")
            .arg(QCoreApplication::applicationFilePath()));
}

} // namespace tochinese
