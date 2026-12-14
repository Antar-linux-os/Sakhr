#include "core/shellipc.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QStandardPaths>
#include <QStringList>

#include <unistd.h>

namespace sakhr {
namespace {

constexpr auto kSocketName = "sakhr-shell";

} // namespace

namespace {

// A Unix socket path is limited to about a hundred characters. A long runtime or
// cache directory therefore cannot hold one: the frame probe runs the shell under a
// temporary HOME whose path is long enough to break the socket, and the shell then
// said another instance owned the panel and exited. A directory that cannot hold the
// socket is skipped, not used and failed on.
constexpr int kSocketNameLength = 12; // "/sakhr-shell"
constexpr int kMaxSocketPath = 100;

bool fitsSocket(const QString &dir)
{
    return !dir.isEmpty() && dir.size() + kSocketNameLength <= kMaxSocketPath;
}

} // namespace

// The socket belongs to one user and must live somewhere only that user can
// write. A bare name puts it in /tmp for everyone: any other user can create the
// file first and stop this user's shell from starting, and two sessions collide
// over one name. So: the runtime directory if the session has one, then the
// per-user runtime directory the system creates, then the user's cache directory,
// and only as a last resort a short name under /tmp that carries the user id.
QString ShellIpc::socketPath()
{
    const QString perUserRun = QStringLiteral("/run/user/") + QString::number(::getuid());
    const QString shortFallback = QStringLiteral("/tmp/sakhr-") + QString::number(::getuid());
    const QStringList candidates = {
        QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation),
        perUserRun,
        QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation),
        shortFallback,
    };
    for (const QString &dir : candidates) {
        if (!fitsSocket(dir))
            continue;
        if (dir == perUserRun) {
            const QFileInfo info(dir);
            if (!info.isDir() || info.ownerId() != ::getuid())
                continue;
        }
        if (!QDir().mkpath(dir))
            continue;
        return dir + QStringLiteral("/") + QString::fromLatin1(kSocketName);
    }
    QDir().mkpath(shortFallback);
    return shortFallback + QStringLiteral("/") + QString::fromLatin1(kSocketName);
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
    socket.connectToServer(socketPath());
    if (!socket.waitForConnected(timeoutMs))
        return false;
    socket.write(command.toUtf8());
    socket.flush();
    socket.waitForBytesWritten(timeoutMs);
    socket.disconnectFromServer();
    return true;
}

} // namespace sakhr
