#include "app/SingleInstanceGuard.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>

namespace smp {

SingleInstanceGuard::SingleInstanceGuard(const QString &serverName, QObject *parent)
    : QObject(parent)
    , m_serverName(serverName)
{
    connect(&m_server, &QLocalServer::newConnection, this, &SingleInstanceGuard::handleNewConnection);
}

SingleInstanceGuard::~SingleInstanceGuard()
{
    if (m_isPrimary) {
        m_server.close();
        QLocalServer::removeServer(m_serverName);
    }
}

bool SingleInstanceGuard::tryForwardToExisting(const QStringList &mediaArgs, int timeoutMs) const
{
    if (m_serverName.isEmpty()) {
        return false;
    }

    QLocalSocket socket;
    socket.connectToServer(m_serverName);
    if (!socket.waitForConnected(timeoutMs)) {
        return false;
    }

    QJsonArray argsArray;
    for (const QString &arg : mediaArgs) {
        argsArray.append(arg);
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("action"), QStringLiteral("open"));
    payload.insert(QStringLiteral("args"), argsArray);

    QByteArray frame = QJsonDocument(payload).toJson(QJsonDocument::Compact);
    frame.append('\n');

    socket.write(frame);
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    socket.waitForReadyRead(200);
    socket.disconnectFromServer();
    return true;
}

bool SingleInstanceGuard::startPrimaryServer()
{
    if (m_isPrimary) {
        return true;
    }
    if (m_serverName.isEmpty()) {
        return false;
    }

    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server.listen(m_serverName)) {
        // Recover from a stale Unix socket left behind by an unclean kill.
        QLocalServer::removeServer(m_serverName);
        if (!m_server.listen(m_serverName)) {
            return false;
        }
    }

    m_isPrimary = true;
    return true;
}

void SingleInstanceGuard::handleNewConnection()
{
    while (QLocalSocket *client = m_server.nextPendingConnection()) {
        if (client->bytesAvailable() == 0) {
            client->waitForReadyRead(100);
        }

        const QByteArray raw = client->readAll().trimmed();
        QStringList parsedArgs;
        if (!raw.isEmpty()) {
            const QJsonDocument doc = QJsonDocument::fromJson(raw);
            if (doc.isObject()) {
                const QJsonArray arr = doc.object().value(QStringLiteral("args")).toArray();
                for (const QJsonValue &val : arr) {
                    const QString str = val.toString().trimmed();
                    if (!str.isEmpty()) {
                        parsedArgs.append(str);
                    }
                }
            }
        }

        client->write("OK\n");
        client->flush();
        client->disconnectFromServer();
        client->deleteLater();

        emit activationRequested(parsedArgs);
    }
}

} // namespace smp
