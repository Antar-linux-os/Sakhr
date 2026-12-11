#include "core/appicon.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QImageReader>
#include <QStandardPaths>

#include <algorithm>

namespace sakhr {
namespace {

// The command a .desktop Exec line runs, without its arguments: the entry for
// "sakhr-files --open /tmp" is the entry for sakhr-files.
QString programOf(const QString &commandLine)
{
    const QString trimmed = commandLine.trimmed();
    if (trimmed.isEmpty())
        return QString();
    int end = 0;
    while (end < trimmed.size() && !trimmed.at(end).isSpace())
        ++end;
    QString program = trimmed.left(end);
    if (program.startsWith(QLatin1Char('"')) && program.endsWith(QLatin1Char('"')))
        program = program.mid(1, program.size() - 2);
    return program;
}

QString baseName(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    return name.isEmpty() ? path : name;
}

// Every directory a theme may put icons in, in the order the theme spec reads
// them: the theme's own directories, then hicolor, then the flat pixmaps.
QStringList iconRoots()
{
    QStringList roots;
    for (const QString &data : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
        roots.append(data + QStringLiteral("/icons"));
        roots.append(data + QStringLiteral("/pixmaps"));
    }
    return roots;
}

// Scalable first, then the sized directories from the largest down. This is the
// theme's own preference order for a fixed pixel size, not a hardcoded path. The
// order is a list of candidates, because a file the machine cannot decode is not
// a mark: a scalable SVG without the image plugin has to give way to the PNG the
// same theme ships.
QStringList candidatesFor(const QString &name)
{
    QStringList found;
    if (name.isEmpty())
        return found;
    if (QFileInfo(name).isAbsolute()) {
        if (QFileInfo::exists(name))
            found.append(name);
        return found;
    }

    const QStringList suffixes = {QStringLiteral(".svg"), QStringLiteral(".png"), QStringLiteral(".xpm")};
    for (const QString &root : iconRoots()) {
        if (root.endsWith(QLatin1String("/pixmaps"))) {
            for (const QString &suffix : suffixes) {
                const QString candidate = root + QLatin1Char('/') + name + suffix;
                if (QFileInfo::exists(candidate))
                    found.append(candidate);
            }
            continue;
        }
        QDir icons(root);
        const QStringList themes = icons.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString &theme : themes) {
            const QDir themeDir(icons.filePath(theme));
            const QString scalable =
                themeDir.filePath(QStringLiteral("scalable/apps/") + name + QStringLiteral(".svg"));
            if (QFileInfo::exists(scalable))
                found.append(scalable);
            QStringList sizes = themeDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
            sizes.sort(Qt::CaseSensitive);
            std::reverse(sizes.begin(), sizes.end());
            for (const QString &size : sizes) {
                for (const QString &suffix : suffixes) {
                    const QString candidate =
                        themeDir.filePath(size + QStringLiteral("/apps/") + name + suffix);
                    if (QFileInfo::exists(candidate))
                        found.append(candidate);
                }
            }
        }
    }
    return found;
}

// The first candidate this machine can actually decode. Without the SVG image
// plugin a scalable file answers no and the PNG beside it answers yes.
QString resolveFile(const QString &name)
{
    for (const QString &candidate : candidatesFor(name)) {
        QImageReader reader(candidate);
        if (reader.canRead())
            return candidate;
    }
    return QString();
}

} // namespace

AppIcon iconForCommand(const QString &command)
{
    AppIcon icon;
    if (command.trimmed().isEmpty())
        return icon;

    const QString wanted = baseName(programOf(command));

    // An entry given by path or by file name is the entry itself.
    QStringList candidates;
    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QDir applications(dir);
        for (const QString &file : applications.entryList({QStringLiteral("*.desktop")}, QDir::Files))
            candidates.append(applications.filePath(file));
    }

    for (const QString &entryPath : candidates) {
        QSettings entry(entryPath, QSettings::IniFormat);
        if (entry.status() != QSettings::NoError)
            continue;
        entry.beginGroup(QStringLiteral("Desktop Entry"));
        if (entry.value(QStringLiteral("Type")).toString() != QLatin1String("Application"))
            continue;
        const QString exec = entry.value(QStringLiteral("Exec")).toString();
        const QString iconName = entry.value(QStringLiteral("Icon")).toString().trimmed();
        const bool sameEntry = baseName(entryPath) == baseName(command);
        const bool sameProgram = !wanted.isEmpty() && baseName(programOf(exec)) == wanted;
        if (!sameEntry && !sameProgram)
            continue;
        icon.name = iconName;
        icon.file = resolveFile(iconName);
        return icon;
    }
    return icon;
}

} // namespace sakhr
