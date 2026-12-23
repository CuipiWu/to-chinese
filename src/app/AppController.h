#pragma once

#include "config/AppConfig.h"
#include "config/ConfigManager.h"

#include <QImage>
#include <QObject>
#include <QPoint>
#include <QPointer>
#include <QString>

namespace tochinese {

class ClipboardWatcher;
class OcrEngine;
class ScreenCaptureManager;
class SingleInstanceIpc;
class TranslationManager;
class TranslationPopup;
class TrayIconManager;

class AppController : public QObject {
    Q_OBJECT

public:
    explicit AppController(bool oneshotMode, QObject* parent = nullptr);
    ~AppController() override;

    // Initializes daemon services (IPC + Tray + Clipboard watcher) when not in oneshot mode.
    bool startDaemon();

    // Actions
    void triggerCapture();
    void triggerTextTranslate(const QString& englishText, const QPoint& anchorPos);

private slots:
    void onIpcCommand(const QString& command);
    void onRegionCaptured(const QImage& croppedImage, const QPoint& anchorPos);
    void onCaptureCancelled();
    void onOcrFinished(const QString& recognizedEnglish);
    void onOcrFailed(const QString& errorMessage);
    void onPopupClosed();
    void trimIdleMemory();

private:
    TranslationPopup* ensurePopupAt(const QPoint& anchorPos);
    void saveConfigAndSync();
    void openConfigFile();
    void reloadConfig();
    void setupGnomeShortcut();

    bool m_oneshotMode = false;
    ConfigManager m_configManager;
    AppConfig m_config;

    SingleInstanceIpc* m_ipc = nullptr;
    TrayIconManager* m_tray = nullptr;
    ClipboardWatcher* m_clipboardWatcher = nullptr;
    ScreenCaptureManager* m_captureManager = nullptr;
    OcrEngine* m_ocrEngine = nullptr;
    TranslationManager* m_translator = nullptr;
    QPointer<TranslationPopup> m_popup;
};

} // namespace tochinese
