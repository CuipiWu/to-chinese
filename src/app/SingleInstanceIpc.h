#pragma once

#include <QObject>
#include <QString>

class QLocalServer;

namespace tochinese {

class SingleInstanceIpc : public QObject {
    Q_OBJECT

public:
    explicit SingleInstanceIpc(QObject* parent = nullptr);
    ~SingleInstanceIpc() override;

    static QString serverName();

    // Tries to send a command to an already-running instance.
    // Returns true if another instance received the command.
    static bool sendCommandToRunningInstance(const QString& command, int timeoutMs = 400);

    // Starts listening as the primary instance.
    bool startServer();

signals:
    void commandReceived(const QString& command);

private slots:
    void onNewConnection();

private:
    QLocalServer* m_server = nullptr;
};

} // namespace tochinese
