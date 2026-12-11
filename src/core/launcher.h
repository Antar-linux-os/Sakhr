#pragma once

#include <QString>
#include <QStringList>

namespace sakhr {

// What a launch attempt resolved to. `ok` is false when the shell could not
// start the program; `error` then says why in one sentence. Nothing here throws
// and nothing exits the shell: a missing binary is an ordinary answer.
struct LaunchResult
{
    bool ok = false;
    QString program;
    QStringList arguments;
    QString error;
};

// Starts programs for the shell. The start menu and the desktop icons both go
// through here, and so will the file manager and Settings: it is the only place
// that knows how a .desktop entry becomes a running process.
class Launcher
{
public:
    // Starts an application, given either as a .desktop id ("firefox.desktop"),
    // a path to one, or a bare command line ("firefox"). The menu's entries are
    // ids; the shortcuts it falls back to are commands.
    static LaunchResult launchApplication(const QString &idOrCommand);

    // Starts a command line. `inTerminal` runs it inside the session's terminal,
    // the same way an entry with Terminal=true does.
    static LaunchResult launchCommand(const QString &command, bool inTerminal = false);

    // The resolution launchApplication does, without starting anything. The
    // build uses it through --launch-dry-run to check field-code handling on a
    // machine where nothing may be started.
    static LaunchResult preview(const QString &idOrCommand);

    // Resolves a .desktop id to a file in the XDG application directories. An
    // absolute path is returned as it is. Empty when nothing matches.
    static QString findDesktopEntry(const QString &id);

    // The terminal this session ships (SAKHR_TERMINAL overrides it). Empty when
    // the machine has none.
    static QString terminalProgram();

private:
    static LaunchResult resolveDesktopEntry(const QString &idOrPath);
    static LaunchResult resolveCommandLine(const QString &command, bool inTerminal);
    static LaunchResult start(const LaunchResult &resolved);
};

} // namespace sakhr
