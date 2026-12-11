#pragma once

#include <QObject>
#include <QString>

class QLocalServer;

namespace sakhr {

// A second launch has to talk to the one already running: the Super key on
// Wayland is bound by the compositor to `sakhr-shell --toggle-menu`, and that
// new process must reach the shell that owns the panel.
class ShellIpc : public QObject
{
    Q_OBJECT

public:
    static QString socketPath();

    explicit ShellIpc(QObject *parent = nullptr);

    // Fails when another shell already owns the socket.
    bool listen();

    // Returns false when no shell is running.
    static bool sendCommand(const QString &command, int timeoutMs = 1500);

signals:
    void commandReceived(const QString &command);

private:
    QLocalServer *m_server = nullptr;
};

} // namespace sakhr
