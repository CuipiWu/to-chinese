#include "app/SingleInstanceIpc.h"

#include <QDir>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <unistd.h>

namespace tochinese {

SingleInstanceIpc::SingleInstanceIpc(QObject* parent)
    : QObject(parent) {}

SingleInstanceIpc::~SingleInstanceIpc() {
    if (m_server) {
        m_server->close();
    }
}

QString SingleInstanceIpc::serverName() {
    const QString runtimeDir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    const QString name = QStringLiteral("to-chinese-%1.sock").arg(static_cast<qulonglong>(::getuid()));
    if (!runtimeDir.isEmpty()) {
        return QDir(runtimeDir).filePath(name);
    }
    return QStringLiteral("/tmp/%1").arg(name);
}

bool SingleInstanceIpc::sendCommandToRunningInstance(const QString& command, int timeoutMs) {
    QLocalSocket socket;
    socket.connectToServer(serverName(), QIODevice::WriteOnly);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }
    const QByteArray payload = command.toUtf8() + '\n';
    socket.write(payload);
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    socket.disconnectFromServer();
    return true;
}

bool SingleInstanceIpc::startServer() {
    const QString path = serverName();

    // Probe whether a live instance is already listening.
    if (sendCommandToRunningInstance(QStringLiteral("PING"), 150)) {
        return false;
    }

    // Remove stale socket file left over from a crash.
    QLocalServer::removeServer(path);

    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_server, &QLocalServer::newConnection, this, &SingleInstanceIpc::onNewConnection);
    return m_server->listen(path);
}

void SingleInstanceIpc::onNewConnection() {
    while (m_server && m_server->hasPendingConnections()) {
        QLocalSocket* client = m_server->nextPendingConnection();
        if (!client) {
            continue;
        }
        connect(client, &QLocalSocket::readyRead, this, [this, client]() {
            const QByteArray data = client->readAll();
            const QString cmd = QString::fromUtf8(data).trimmed();
            if (!cmd.isEmpty() && cmd != QStringLiteral("PING")) {
                emit commandReceived(cmd);
            }
            client->disconnectFromServer();
        });
        connect(client, &QLocalSocket::disconnected, client, &QLocalSocket::deleteLater);
    }
}

} // namespace tochinese
