#pragma once

#include "config/AppConfig.h"

#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

namespace tochinese {

class TrayIconManager : public QObject {
    Q_OBJECT

public:
    explicit TrayIconManager(QObject* parent = nullptr);
    ~TrayIconManager() override;

    void show();
    void syncFromConfig(const AppConfig& config);
    void showNotification(const QString& title, const QString& message);

    static QIcon createAppIcon();

signals:
    void captureRequested();
    void toggleCopyAutoTranslate(bool enabled);
    void toggleSelectionAutoTranslate(bool enabled);
    void preferredEngineSelected(const QString& engineId);
    void themeSelected(const QString& theme);
    void toggleAutostart(bool enabled);
    void openConfigRequested();
    void reloadConfigRequested();
    void setupShortcutRequested();
    void quitRequested();

private:
    QSystemTrayIcon* m_tray = nullptr;
    QMenu* m_menu = nullptr;

    QAction* m_copyWatchAction = nullptr;
    QAction* m_selectionWatchAction = nullptr;
    QAction* m_autostartAction = nullptr;
    QActionGroup* m_engineGroup = nullptr;
    QActionGroup* m_themeGroup = nullptr;
};

} // namespace tochinese
