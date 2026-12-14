#include "core/launcher.h"

#include <cerrno>
#include <csignal>
#include <sys/types.h>

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEventLoop>
#include <QThread>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QStringConverter>
#include <QTextStream>

#include "core/theme.h"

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

// QSettings unquotes INI values, and that destroys the quoting an Exec line
// depends on: "-title \"من القائمة\"" would come back with its quotes gone and
// the title would split into two arguments. The entry is read line by line so
// the Exec line reaches the splitter exactly as the file wrote it.
bool readDesktopEntry(const QString &path, QString *exec, bool *inTerminal, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = QStringLiteral("%1 could not be read").arg(path);
        return false;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    bool inGroup = false;
    bool sawGroup = false;
    while (!in.atEnd()) {
        const QString line = in.readLine();
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
            continue;
        if (trimmed.startsWith(QLatin1Char('['))) {
            inGroup = trimmed == QLatin1String("[Desktop Entry]");
            sawGroup = sawGroup || inGroup;
            continue;
        }
        if (!inGroup)
            continue;
        const int equals = line.indexOf(QLatin1Char('='));
        if (equals <= 0)
            continue;
        const QString key = line.left(equals).trimmed();
        const QString value = line.mid(equals + 1).trimmed();
        if (key == QLatin1String("Exec"))
            *exec = value;
        else if (key == QLatin1String("Terminal"))
            *inTerminal = value.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0;
    }

    if (!sawGroup) {
        *error = QStringLiteral("%1 has no [Desktop Entry] group").arg(path);
        return false;
    }
    return true;
}

} // namespace

QString Launcher::terminalProgram()
{
    const QString override = qEnvironmentVariable("SAKHR_TERMINAL");
    if (!override.isEmpty())
        return override;

    // The edition's own terminal, by name, from one word in a file the image
    // ships: Home carries konsole and the light edition carries qterminal, and a
    // third emulator arriving in a package list must not silently change which one
    // the desktop opens. Without this the picker took the first one it found, which
    // is why a walk on an image that happened to carry qterminal opened qterminal
    // while the shipping Home image opens konsole, and nothing said so.
    QString intended;
    QFile wanted(QStringLiteral("/etc/sakhr/terminal"));
    if (wanted.open(QIODevice::ReadOnly | QIODevice::Text))
        intended = QString::fromUtf8(wanted.readAll()).trimmed();

    QStringList candidates;
    if (!intended.isEmpty())
        candidates << intended;
    for (const char *candidate : {"sakhr-terminal", "konsole", "qterminal", "foot", "xterm",
                                  "lxterminal", "gnome-terminal", "alacritty", "kitty"})
        candidates << QString::fromLatin1(candidate);

    for (const QString &candidate : candidates) {
        const QString found = QStandardPaths::findExecutable(candidate);
        if (found.isEmpty())
            continue;
        // Said out loud, in the session log, because which terminal the desktop
        // opens is otherwise only visible by looking at a window's title.
        if (!intended.isEmpty() && candidate != intended)
            qWarning("sakhr-shell: the edition's terminal %s is not installed; using %s",
                     qUtf8Printable(intended), qUtf8Printable(candidate));
        else
            qInfo("sakhr-shell: the session's terminal is %s", qUtf8Printable(candidate));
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

    QString exec;
    bool inTerminal = false;
    if (!readDesktopEntry(path, &exec, &inTerminal, &result.error))
        return result;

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
    const QString entry = findDesktopEntry(idOrCommand);
    if (!entry.isEmpty()) {
        const LaunchResult byEntry = resolveDesktopEntry(idOrCommand);
        if (byEntry.ok)
            return byEntry;
        // A path that exists but is not a .desktop file is not an entry at all:
        // a script a person pinned, or a program named by its path. Those run
        // as the command line they are, instead of failing as a broken entry.
        if (!entry.endsWith(QLatin1String(".desktop")))
            return resolveCommandLine(idOrCommand, false);
        return byEntry;
    }
    return resolveCommandLine(idOrCommand, false);
}

LaunchResult Launcher::start(const LaunchResult &resolved)
{
    LaunchResult result = resolved;
    if (!result.ok) {
        qWarning("sakhr-shell: launch failed: %s", qUtf8Printable(result.error));
        return result;
    }

    // The environment the child gets. A KDE application - konsole is the one on
    // this desktop - draws its toolbar and menu bar from a palette it reads
    // itself, so it needs to be told which plugin reads ~/.config/kdeglobals;
    // without that it takes Qt's built-in light palette and stays light inside a
    // dark window. Only in the dark mode: a light session keeps exactly the
    // environment it had before this existed, so nothing about it moves.
    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (theme::darkMode())
        env.insert(QStringLiteral("QT_QPA_PLATFORMTHEME"), QStringLiteral("KDE"));
    else
        env.remove(QStringLiteral("QT_QPA_PLATFORMTHEME"));
    proc.setProcessEnvironment(env);
    proc.setProgram(result.program);
    proc.setArguments(result.arguments);
    proc.setWorkingDirectory(QDir::homePath());

    // Detached: the application outlives the shell and is not its child, so
    // closing the shell never takes the applications down with it.
    qint64 childPid = 0;
    if (!proc.startDetached(&childPid)) {
        result.ok = false;
        result.error = QStringLiteral("could not start %1").arg(result.program);
        qWarning("sakhr-shell: launch failed: %s", qUtf8Printable(result.error));
        return result;
    }

    // A fork is not a start. startDetached returns true when the child was
    // created, so a program that dies in its first second was reported to the
    // person as opened: no window, no notice, nothing in the log. Every launch
    // path on this desktop goes through here - the tiles, the menu, the pinned
    // buttons, recent files - so that gap was every application's gap.
    //
    // The child is still detached and the shell does not wait for it: it is asked
    // once whether it is alive, a second and a half after the fork, and a program
    // that is alive then passes whatever it does afterwards, so a slow start is
    // never a failure. A program that is already gone is reported as a failure, so
    // the caller's own notice («تعذّر تشغيل ...») appears for it.
    //
    // Its exit code cannot be read: the child is not this process's child any
    // more, so it is reparented and reaped elsewhere. What is known, and logged,
    // is that it exited within that window - which is the fact the person needs.
    if (childPid > 0) {
        // The wait does not freeze the desktop: events are processed between the
        // checks so the menu closes and the panel keeps drawing, and user input is
        // excluded so a second click cannot re-enter a launch while this one is
        // being checked. Thirty checks at fifty milliseconds is the second and a
        // half.
        bool alive = true;
        for (int i = 0; i < 30; ++i) {
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
            QThread::msleep(50);
            if (::kill(static_cast<pid_t>(childPid), 0) != 0 && errno == ESRCH) {
                alive = false;
                break;
            }
        }
        if (!alive) {
            result.ok = false;
            result.error = QStringLiteral("أُغلق البرنامج فور فتحه. حاول تشغيله مرة أخرى.");
            qWarning("sakhr-shell: %s started and was gone within 1.5 s (pid %lld); "
                     "its exit code is not readable because the child is detached",
                     qUtf8Printable(result.program), static_cast<long long>(childPid));
        }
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
