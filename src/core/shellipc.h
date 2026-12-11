#pragma once

#include <QObject>
#include <QString>

#include <functional>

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

    // Why listen() refused, for the notice the caller puts on the screen.
    QString errorString() const { return m_error; }

    explicit ShellIpc(QObject *parent = nullptr);

    // Fails when another shell already owns the socket.
    bool listen();

    // Returns false when no shell is running.
    static bool sendCommand(const QString &command, int timeoutMs = 1500);

    // What the running shell is showing right now ("menu=1 quick=0"). The
    // shortcut probe reads this instead of guessing from the window list.
    void setStateProvider(std::function<QString()> provider);

    static bool queryState(QString *state, int timeoutMs = 1500);

signals:
    void commandReceived(const QString &command);

private:
    QLocalServer *m_server = nullptr;
    QString m_error;
    std::function<QString()> m_stateProvider;
};

} // namespace sakhr
