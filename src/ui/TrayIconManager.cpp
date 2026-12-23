#include "ui/TrayIconManager.h"

#include <QFont>
#include <QPainter>
#include <QPair>
#include <QPixmap>
#include <QSignalBlocker>

namespace tochinese {

TrayIconManager::TrayIconManager(QObject* parent)
    : QObject(parent) {
    m_tray = new QSystemTrayIcon(createAppIcon(), this);
    m_tray->setToolTip(QStringLiteral("to-chinese — 轻量英译中工具"));

    m_menu = new QMenu();

    QAction* captureAct = m_menu->addAction(QStringLiteral("框选截图翻译"));
    connect(captureAct, &QAction::triggered, this, &TrayIconManager::captureRequested);

    m_menu->addSeparator();

    m_copyWatchAction = m_menu->addAction(QStringLiteral("划词复制自动翻译 (Ctrl+C)"));
    m_copyWatchAction->setCheckable(true);
    connect(m_copyWatchAction, &QAction::toggled, this, &TrayIconManager::toggleCopyAutoTranslate);

    m_selectionWatchAction = m_menu->addAction(QStringLiteral("纯划词即译 (X11 选中)"));
    m_selectionWatchAction->setCheckable(true);
    connect(m_selectionWatchAction, &QAction::toggled, this, &TrayIconManager::toggleSelectionAutoTranslate);

    m_menu->addSeparator();

    // Translation engine selector submenu
    QMenu* engineMenu = m_menu->addMenu(QStringLiteral("翻译引擎"));
    m_engineGroup = new QActionGroup(this);
    m_engineGroup->setExclusive(true);

    const QList<QPair<QString, QString>> engines = {
        {QStringLiteral("auto"), QStringLiteral("自动优先级 (有道 → GLM → 免费 → 本地)")},
        {QStringLiteral("youdao"), QStringLiteral("有道云文本翻译 (需 AppKey)")},
        {QStringLiteral("glm"), QStringLiteral("GLM-4.7-Flash (需 API Key)")},
        {QStringLiteral("free_bing"), QStringLiteral("免费免 Key (Bing)")},
        {QStringLiteral("free_mymemory"), QStringLiteral("免费免 Key (MyMemory)")},
        {QStringLiteral("free_google"), QStringLiteral("免费免 Key (Google)")},
        {QStringLiteral("local_llm"), QStringLiteral("本地大模型 (Ollama / RTX 4060)")},
        {QStringLiteral("offline"), QStringLiteral("仅本地离线兜底")}
    };
    for (const auto& item : engines) {
        QAction* act = engineMenu->addAction(item.second);
        act->setCheckable(true);
        act->setData(item.first);
        m_engineGroup->addAction(act);
        connect(act, &QAction::triggered, this, [this, id = item.first]() {
            emit preferredEngineSelected(id);
        });
    }

    // Theme selector submenu
    QMenu* themeMenu = m_menu->addMenu(QStringLiteral("窗口主题"));
    m_themeGroup = new QActionGroup(this);
    m_themeGroup->setExclusive(true);

    QAction* darkAct = themeMenu->addAction(QStringLiteral("深色模式 (Dark)"));
    darkAct->setCheckable(true);
    darkAct->setData(QStringLiteral("dark"));
    m_themeGroup->addAction(darkAct);
    connect(darkAct, &QAction::triggered, this, [this]() { emit themeSelected(QStringLiteral("dark")); });

    QAction* lightAct = themeMenu->addAction(QStringLiteral("浅色模式 (Light)"));
    lightAct->setCheckable(true);
    lightAct->setData(QStringLiteral("light"));
    m_themeGroup->addAction(lightAct);
    connect(lightAct, &QAction::triggered, this, [this]() { emit themeSelected(QStringLiteral("light")); });

    m_menu->addSeparator();

    m_autostartAction = m_menu->addAction(QStringLiteral("开机自启动"));
    m_autostartAction->setCheckable(true);
    connect(m_autostartAction, &QAction::toggled, this, &TrayIconManager::toggleAutostart);

    QAction* openConfigAct = m_menu->addAction(QStringLiteral("打开配置文件 (config.toml)"));
    connect(openConfigAct, &QAction::triggered, this, &TrayIconManager::openConfigRequested);

    QAction* reloadConfigAct = m_menu->addAction(QStringLiteral("重新加载配置"));
    connect(reloadConfigAct, &QAction::triggered, this, &TrayIconManager::reloadConfigRequested);

    QAction* shortcutAct = m_menu->addAction(QStringLiteral("绑定 GNOME 系统快捷键..."));
    connect(shortcutAct, &QAction::triggered, this, &TrayIconManager::setupShortcutRequested);

    m_menu->addSeparator();

    QAction* quitAct = m_menu->addAction(QStringLiteral("退出"));
    connect(quitAct, &QAction::triggered, this, &TrayIconManager::quitRequested);

    m_tray->setContextMenu(m_menu);

    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
            emit captureRequested();
        }
    });
}

TrayIconManager::~TrayIconManager() {
    delete m_menu;
}

void TrayIconManager::show() {
    if (m_tray) {
        m_tray->show();
    }
}

void TrayIconManager::syncFromConfig(const AppConfig& config) {
    if (m_copyWatchAction) {
        const QSignalBlocker blocker(m_copyWatchAction);
        m_copyWatchAction->setChecked(config.clipboard.autoTranslateOnCopy);
    }
    if (m_selectionWatchAction) {
        const QSignalBlocker blocker(m_selectionWatchAction);
        m_selectionWatchAction->setChecked(config.clipboard.autoTranslateOnSelection);
    }
    if (m_autostartAction) {
        const QSignalBlocker blocker(m_autostartAction);
        m_autostartAction->setChecked(config.autostart);
    }
    if (m_engineGroup) {
        for (QAction* act : m_engineGroup->actions()) {
            const QSignalBlocker blocker(act);
            act->setChecked(act->data().toString() == config.translate.preferredEngine);
        }
    }
    if (m_themeGroup) {
        const QString theme = config.ui.theme.toLower() == QStringLiteral("light")
                                  ? QStringLiteral("light")
                                  : QStringLiteral("dark");
        for (QAction* act : m_themeGroup->actions()) {
            const QSignalBlocker blocker(act);
            act->setChecked(act->data().toString() == theme);
        }
    }
}

void TrayIconManager::showNotification(const QString& title, const QString& message) {
    if (m_tray && m_tray->isVisible()) {
        m_tray->showMessage(title, message, QSystemTrayIcon::Information, 3500);
    }
}

QIcon TrayIconManager::createAppIcon() {
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);

    p.setPen(Qt::NoPen);
    p.setBrush(QColor(37, 99, 235));
    p.drawRoundedRect(4, 4, 56, 56, 14, 14);

    p.setPen(Qt::white);
    QFont font;
    font.setBold(true);
    font.setPixelSize(34);
    p.setFont(font);
    p.drawText(pm.rect(), Qt::AlignCenter, QStringLiteral("译"));

    return QIcon(pm);
}

} // namespace tochinese
