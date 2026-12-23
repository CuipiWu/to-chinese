#include "app/AppController.h"
#include "app/SingleInstanceIpc.h"
#include "config/ConfigManager.h"
#include "ui/TrayIconManager.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCursor>
#include <QGuiApplication>
#include <QTextStream>

int main(int argc, char* argv[]) {
    // Preserve exact fractional scaling factors on multi-monitor X11 setups.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("to-chinese"));
    app.setApplicationVersion(QStringLiteral(TO_CHINESE_VERSION));
    app.setWindowIcon(tochinese::TrayIconManager::createAppIcon());

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("轻量级 Ubuntu 屏幕框选 OCR 与划词复制英译中工具"));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption captureOpt(
        QStringList{QStringLiteral("c"), QStringLiteral("capture")},
        QStringLiteral("立即触发屏幕框选截图翻译（若后台已运行则秒级唤醒）"));
    QCommandLineOption oneshotOpt(
        QStringLiteral("oneshot"),
        QStringLiteral("零常驻单次运行模式：翻译窗口关闭后立即退出进程（待机 0 MB 内存）"));
    QCommandLineOption textOpt(
        QStringList{QStringLiteral("t"), QStringLiteral("text")},
        QStringLiteral("直接翻译指定英文文本"),
        QStringLiteral("english"));
    QCommandLineOption configPathOpt(
        QStringLiteral("config-path"),
        QStringLiteral("输出配置文件路径并退出"));

    parser.addOption(captureOpt);
    parser.addOption(oneshotOpt);
    parser.addOption(textOpt);
    parser.addOption(configPathOpt);
    parser.process(app);

    if (parser.isSet(configPathOpt)) {
        tochinese::ConfigManager cfg;
        cfg.ensureDefaultConfigExists();
        QTextStream(stdout) << cfg.configFilePath() << '\n';
        return 0;
    }

    const bool wantCapture = parser.isSet(captureOpt);
    const bool wantText = parser.isSet(textOpt);
    const bool oneshot = parser.isSet(oneshotOpt);

    // If invoked via GNOME shortcut (--capture) or CLI (--text), first forward to
    // the already-running lightweight tray daemon via Unix socket.
    if (!oneshot && wantCapture) {
        if (tochinese::SingleInstanceIpc::sendCommandToRunningInstance(QStringLiteral("CAPTURE"))) {
            return 0;
        }
        // No daemon running: fall back cleanly to zero-resident one-shot capture!
        app.setQuitOnLastWindowClosed(false);
        tochinese::AppController controller(/*oneshotMode=*/true);
        controller.triggerCapture();
        return app.exec();
    }

    if (!oneshot && wantText) {
        const QString text = parser.value(textOpt).trimmed();
        if (tochinese::SingleInstanceIpc::sendCommandToRunningInstance(QStringLiteral("TEXT:") + text)) {
            return 0;
        }
        app.setQuitOnLastWindowClosed(false);
        tochinese::AppController controller(/*oneshotMode=*/true);
        controller.triggerTextTranslate(text, QCursor::pos());
        return app.exec();
    }

    if (oneshot) {
        app.setQuitOnLastWindowClosed(false);
        tochinese::AppController controller(/*oneshotMode=*/true);
        if (wantText) {
            controller.triggerTextTranslate(parser.value(textOpt).trimmed(), QCursor::pos());
        } else {
            controller.triggerCapture();
        }
        return app.exec();
    }

    // Default daemon mode: ultra-light tray icon + clipboard watcher + IPC listener.
    app.setQuitOnLastWindowClosed(false);
    tochinese::AppController controller(/*oneshotMode=*/false);
    if (!controller.startDaemon()) {
        // Another instance is already active; trigger capture as a friendly action.
        tochinese::SingleInstanceIpc::sendCommandToRunningInstance(QStringLiteral("CAPTURE"));
        return 0;
    }

    return app.exec();
}
