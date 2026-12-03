#pragma once

#include <QLocalServer>
#include <QObject>
#include <QString>
#include <QStringList>

namespace smp {

/**
 * Single-instance desktop IPC guard using QLocalServer / QLocalSocket.
 * Forwards CLI media arguments from secondary launches to the running primary window.
 */
class SingleInstanceGuard : public QObject {
    Q_OBJECT

public:
    explicit SingleInstanceGuard(const QString &serverName, QObject *parent = nullptr);
    ~SingleInstanceGuard() override;

    SingleInstanceGuard(const SingleInstanceGuard &) = delete;
    SingleInstanceGuard &operator=(const SingleInstanceGuard &) = delete;

    [[nodiscard]] bool isPrimary() const noexcept { return m_isPrimary; }
    [[nodiscard]] bool tryForwardToExisting(const QStringList &mediaArgs, int timeoutMs = 400) const;
    [[nodiscard]] bool startPrimaryServer();

signals:
    void activationRequested(const QStringList &mediaArgs);

private:
    void handleNewConnection();

    QString m_serverName;
    QLocalServer m_server;
    bool m_isPrimary = false;
};

} // namespace smp
