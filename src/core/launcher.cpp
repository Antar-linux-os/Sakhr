#include "core/launcher.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>

namespace sakhr {
namespace {

// Splits a command line the way the desktop entry spec describes: whitespace
// separates arguments, double quotes group, and a backslash escapes the next
// character.
QStringList splitCommandLine(const QString &line)
{
    QStringList tokens;
    QString current;
    bool inQuotes = false;
    bool started = false;

    for (int i = 0; i < line.size(); ++i) {
        const QChar c = line.at(i);
        if (c == QLatin1Char('\\') && i + 1 < line.size()) {
            current.append(line.at(++i));
            started = true;
            continue;
        }
        if (c == QLatin1Char('"')) {
            inQuotes = !inQuotes;
            started = true;
            continue;
        }
        if (!inQuotes && c.isSpace()) {
            if (started) {
                tokens.append(current);
                current.clear();
                started = false;
            }
            continue;
        }
        current.append(c);
        started = true;
    }
    if (started)
        tokens.append(current);
    return tokens;
}

// %f %F %u %U %i %c %k and the deprecated %d %D %n %N %v %m are replaced by the
// application, not by us: the shell passes no files, so they are dropped.
bool isFieldCode(const QString &token)
{
    if (token.size() != 2 || token.at(0) != QLatin1Char('%'))
        return false;
    static const QString codes = QStringLiteral("fFuUickdDnNvm");
    return codes.contains(token.at(1));
}

QStringList stripFieldCodes(const QStringList &tokens)
{
    QStringList out;
    out.reserve(tokens.size());
    for (const QString &token : tokens) {
        if (token == QLatin1String("%%")) {
            out.append(QStringLiteral("%"));
            continue;
        }
        if (isFieldCode(token))
            continue;
        QString kept = token;
        kept.replace(QLatin1String("%%"), QStringLiteral("%"));
        out.append(kept);
    }
    return out;
}

// How a terminal takes the command to run inside it.
QStringList terminalArguments(const QString &terminal, const QStringList &command)
{
    const QString base = QFileInfo(terminal).fileName();
    QStringList args;
    if (base == QLatin1String("gnome-terminal"))
        args.append(QStringLiteral("--"));
    else if (base == QLatin1String("kitty") || base == QLatin1String("wezterm"))
        args.append(QStringLiteral("start")); // kitty/wezterm: `start -- cmd`
    else
        args.append(QStringLiteral("-e"));
    args.append(command);
    return args;
}

// Turns the first token into an absolute path, so a detached application does
// not depend on the PATH the shell happened to start with.
bool resolveProgram(const QString &program, QString *resolved, QString *error)
{
    if (program.isEmpty()) {
        *error = QStringLiteral("the command line starts with nothing to run");
        return false;
    }
    if (!program.contains(QLatin1Char('/'))) {
        const QString found = QStandardPaths::findExecutable(program);
        if (found.isEmpty()) {
            *error = QStringLiteral("%1 is not installed").arg(program);
            return false;
        }
        *resolved = found;
        return true;
    }
    const QFileInfo info(program);
    if (!info.exists()) {
        *error = QStringLiteral("%1 does not exist").arg(program);
        return false;
    }
    if (!info.isExecutable()) {
        *error = QStringLiteral("%1 is not executable").arg(program);
        return false;
    }
    *resolved = info.absoluteFilePath();
    return true;
}

} // namespace

QString Launcher::terminalProgram()
{
    const QString override = qEnvironmentVariable("SAKHR_TERMINAL");
    if (!override.isEmpty())
        return override;

    static const char *const candidates[] = {
        "sakhr-terminal", "qterminal", "foot", "xterm", "konsole", "gnome-terminal",
        "alacritty", "kitty",
    };
    for (const char *candidate : candidates) {
        const QString found = QStandardPaths::findExecutable(QString::fromLatin1(candidate));
        if (!found.isEmpty())
            return found;
    }
    return QString();
}

QString Launcher::findDesktopEntry(const QString &id)
{
    if (id.isEmpty())
        return QString();

    if (id.contains(QLatin1Char('/'))) {
        const QString absolute =
            QDir::isAbsolutePath(id) ? id : QDir::current().absoluteFilePath(id);
        return QFileInfo::exists(absolute) ? absolute : QString();
    }

    const QStringList dirs =
        QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QString candidate = QDir(dir).filePath(id);
        if (QFileInfo::exists(candidate))
            return candidate;
    }
    return QString();
}

LaunchResult Launcher::resolveDesktopEntry(const QString &idOrPath)
{
    LaunchResult result;

    const QString path = findDesktopEntry(idOrPath);
    if (path.isEmpty()) {
        result.error = QStringLiteral("no desktop entry named %1").arg(idOrPath);
        return result;
    }

    QSettings entry(path, QSettings::IniFormat);
    if (entry.status() != QSettings::NoError) {
        result.error = QStringLiteral("%1 could not be read").arg(path);
        return result;
    }

    entry.beginGroup(QStringLiteral("Desktop Entry"));
    const QString exec = entry.value(QStringLiteral("Exec")).toString();
    const bool inTerminal = entry.value(QStringLiteral("Terminal")).toBool();
    entry.endGroup();

    if (exec.isEmpty()) {
        result.error = QStringLiteral("%1 has no Exec line").arg(path);
        return result;
    }

    QStringList tokens = stripFieldCodes(splitCommandLine(exec));
    if (tokens.isEmpty()) {
        result.error = QStringLiteral("%1 has an empty Exec line").arg(path);
        return result;
    }

    const QString program = tokens.takeFirst();
    QString resolved;
    if (!resolveProgram(program, &resolved, &result.error))
        return result;

    if (inTerminal) {
        const QString terminal = terminalProgram();
        if (terminal.isEmpty()) {
            result.error = QStringLiteral("%1 asks for a terminal and this machine has none")
                               .arg(path);
            return result;
        }
        result.program = terminal;
        result.arguments = terminalArguments(terminal, QStringList{resolved} + tokens);
    } else {
        result.program = resolved;
        result.arguments = tokens;
    }
    result.ok = true;
    return result;
}

LaunchResult Launcher::resolveCommandLine(const QString &command, bool inTerminal)
{
    LaunchResult result;

    QStringList tokens = stripFieldCodes(splitCommandLine(command));
    if (tokens.isEmpty()) {
        result.error = QStringLiteral("nothing to run");
        return result;
    }

    // The session's own terminal, whatever this machine calls it.
    if (tokens.first() == QLatin1String("sakhr-terminal")) {
        const QString terminal = terminalProgram();
        if (terminal.isEmpty()) {
            result.error = QStringLiteral("this machine has no terminal emulator");
            return result;
        }
        tokens.removeFirst();
        result.program = terminal;
        result.arguments = tokens;
        result.ok = true;
        return result;
    }

    const QString program = tokens.takeFirst();
    QString resolved;
    if (!resolveProgram(program, &resolved, &result.error))
        return result;

    if (inTerminal) {
        const QString terminal = terminalProgram();
        if (terminal.isEmpty()) {
            result.error = QStringLiteral("this machine has no terminal emulator");
            return result;
        }
        result.program = terminal;
        result.arguments = terminalArguments(terminal, QStringList{resolved} + tokens);
    } else {
        result.program = resolved;
        result.arguments = tokens;
    }
    result.ok = true;
    return result;
}

LaunchResult Launcher::preview(const QString &idOrCommand)
{
    if (!findDesktopEntry(idOrCommand).isEmpty())
        return resolveDesktopEntry(idOrCommand);
    return resolveCommandLine(idOrCommand, false);
}

LaunchResult Launcher::start(const LaunchResult &resolved)
{
    LaunchResult result = resolved;
    if (!result.ok) {
        qWarning("sakhr-shell: launch failed: %s", qUtf8Printable(result.error));
        return result;
    }

    // Detached: the application outlives the shell and is not its child, so
    // closing the shell never takes the applications down with it.
    if (!QProcess::startDetached(result.program, result.arguments, QDir::homePath())) {
        result.ok = false;
        result.error = QStringLiteral("could not start %1").arg(result.program);
        qWarning("sakhr-shell: launch failed: %s", qUtf8Printable(result.error));
    }
    return result;
}

LaunchResult Launcher::launchApplication(const QString &idOrCommand)
{
    return start(preview(idOrCommand));
}

LaunchResult Launcher::launchCommand(const QString &command, bool inTerminal)
{
    return start(resolveCommandLine(command, inTerminal));
}

} // namespace sakhr
