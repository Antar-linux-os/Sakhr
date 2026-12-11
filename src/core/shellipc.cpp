#include "core/shellipc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>

#include <unistd.h>

namespace sakhr {
namespace {

constexpr auto kSocketName = "sakhr-shell";

} // namespace

// The socket belongs to one user and must live somewhere only that user can
// write. A bare name puts it in /tmp for everyone: any other user can create the
// file first and stop this user's shell from starting, and two sessions collide
// over the same name. So: the runtime directory if the session has one, then the
// per-user runtime directory systemd/elogind creates, then the user's cache
// directory, and only as a last resort a name that carries the user id.
QString ShellIpc::socketPath()
{
    QString dir = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (dir.isEmpty()) {
        const QString perUser = QStringLiteral("/run/user/") + QString::number(::getuid());
        const QFileInfo info(perUser);
        if (info.isDir() && info.ownerId() == ::getuid())
            dir = perUser;
    }
    if (dir.isEmpty())
        dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    if (dir.isEmpty())
        dir = QDir::tempPath() + QStringLiteral("/sakhr-") + QString::number(::getuid());
    QDir().mkpath(dir);
    return dir + QStringLiteral("/") + QString::fromLatin1(kSocketName);
}

ShellIpc::ShellIpc(QObject *parent)
    : QObject(parent)
{
}

bool ShellIpc::listen()
{
    const QString path = socketPath();
    QLocalServer::removeServer(path);

    m_server = new QLocalServer(this);
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_server->listen(path)) {
        m_error = m_server->errorString();
        return false;
    }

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
    socket.connectToServer(socketPath());
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write("state");
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    if (!socket.waitForReadyRead(timeoutMs))
        return false;
    if (state)
        *state = QString::fromUtf8(socket.readAll()).trimmed();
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
