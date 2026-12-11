#include "core/shellipc.h"

#include <QDir>
#include <QFile>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>

namespace sakhr {
namespace {

constexpr auto kSocketName = "sakhr-shell";

} // namespace

QString ShellIpc::socketPath()
{
    QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (runtime.isEmpty())
        runtime = QDir::tempPath();
    return runtime + QStringLiteral("/") + QString::fromLatin1(kSocketName);
}

ShellIpc::ShellIpc(QObject *parent)
    : QObject(parent)
{
}

bool ShellIpc::listen()
{
    QLocalServer::removeServer(QString::fromLatin1(kSocketName));

    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(QString::fromLatin1(kSocketName)))
        return false;

    connect(m_server, &QLocalServer::newConnection, this, [this]() {
        while (QLocalSocket *socket = m_server->nextPendingConnection()) {
            connect(socket, &QLocalSocket::disconnected, socket, &QLocalSocket::deleteLater);
            connect(socket, &QLocalSocket::readyRead, this, [this, socket]() {
                const QString command = QString::fromUtf8(socket->readAll()).trimmed();
                if (command == QLatin1String("state")) {
                    const QString state = m_stateProvider ? m_stateProvider() : QString();
                    socket->write(state.toUtf8());
                    socket->flush();
                    socket->disconnectFromServer();
                    return;
                }
                if (!command.isEmpty())
                    emit commandReceived(command);
                socket->write("ok");
                socket->flush();
                socket->disconnectFromServer();
            });
        }
    });
    return true;
}

void ShellIpc::setStateProvider(std::function<QString()> provider)
{
    m_stateProvider = std::move(provider);
}

bool ShellIpc::queryState(QString *state, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(QString::fromLatin1(kSocketName));
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write("state");
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    // The answer is one line, but a local socket hands it over in pieces: read
    // until the shell closes its end. A half-read answer drops the fields at the
    // end, and a field that is missing would read as a field the shell does not
    // report.
    QByteArray data;
    while (socket.state() == QLocalSocket::ConnectedState) {
        if (socket.waitForReadyRead(timeoutMs))
            data += socket.readAll();
        else if (socket.bytesAvailable() > 0)
            data += socket.readAll();
        else
            break;
    }
    data += socket.readAll();
    if (state)
        *state = QString::fromUtf8(data).trimmed();
    socket.disconnectFromServer();
    return true;
}

bool ShellIpc::sendCommand(const QString &command, int timeoutMs)
{
    QLocalSocket socket;
    socket.connectToServer(QString::fromLatin1(kSocketName));
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write(command.toUtf8());
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    socket.disconnectFromServer();
    return true;
}

} // namespace sakhr
