#include "core/programs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

namespace sakhr::programs {

QStringList searchPaths()
{
    const QString override = qEnvironmentVariable("SAKHR_APPLICATIONS_DIRS");
    if (!override.isEmpty())
        return override.split(QLatin1Char(':'), Qt::SkipEmptyParts);
    QStringList paths;
    const QString home = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (!home.isEmpty())
        paths.append(home + QStringLiteral("/applications"));
    paths.append(QStringLiteral("/usr/local/share/applications"));
    paths.append(QStringLiteral("/usr/share/applications"));
    return paths;
}

Program parseEntry(const QString &text)
{
    Program program;
    bool hidden = false;
    QString plainName;
    QString arabicName;
    const QStringList lines = text.split(QLatin1Char('\n'));
    bool inDesktopEntry = false;
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            inDesktopEntry = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        if (!inDesktopEntry)
            continue;
        if (line.startsWith(QLatin1String("Name[ar"))) {
            // Name[ar], Name[ar_EG], Name[ar_SA]: the Arabic name is what this
            // shell shows. An entry without one keeps its plain Name= rather
            // than showing an empty row.
            const int close = line.indexOf(QLatin1Char(']'));
            if (arabicName.isEmpty() && close > 5 && line.mid(5, close - 5).startsWith(QLatin1String("ar")))
                arabicName = line.mid(close + 1).trimmed();
        } else if (line.startsWith(QLatin1String("Name="))) {
            if (plainName.isEmpty())
                plainName = line.mid(5).trimmed();
        } else if (line.startsWith(QLatin1String("Exec=")) && program.command.isEmpty()) {
            // Field codes (%U, %f, %i) are launcher placeholders, not arguments.
            QString command = line.mid(5).trimmed();
            const int percent = command.indexOf(QLatin1Char('%'));
            if (percent >= 0)
                command = command.left(percent).trimmed();
            program.command = command;
        } else if (line == QLatin1String("NoDisplay=true")) {
            hidden = true;
        }
    }
    program.name = arabicName.isEmpty() ? plainName : arabicName;
    if (hidden || program.name.isEmpty() || program.command.isEmpty())
        return Program();
    return program;
}

QVector<Program> installed(const QStringList &paths)
{
    QVector<Program> found;
    const QStringList dirs = paths.isEmpty() ? searchPaths() : paths;
    for (const QString &path : dirs) {
        const QDir dir(path);
        const QStringList files = dir.entryList({QStringLiteral("*.desktop")}, QDir::Files, QDir::Name);
        for (const QString &file : files) {
            QFile entry(dir.filePath(file));
            if (!entry.open(QIODevice::ReadOnly | QIODevice::Text))
                continue;
            const Program program = parseEntry(QString::fromUtf8(entry.readAll()));
            if (program.command.isEmpty())
                continue;
            bool seen = false;
            for (const Program &existing : found) {
                if (existing.command == program.command) {
                    seen = true;
                    break;
                }
            }
            if (!seen)
                found.append(program);
        }
    }
    return found;
}

QString nameFor(const QString &command, const QVector<Program> &list)
{
    if (command.isEmpty())
        return QString();
    for (const Program &program : list) {
        if (program.command == command || program.command.startsWith(command))
            return program.name;
    }
    return QString();
}

} // namespace sakhr::programs
