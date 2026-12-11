#include "core/recentfiles.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
#include <QXmlStreamReader>

#include <algorithm>

namespace sakhr {
namespace {

QDateTime parseWhen(const QString &text)
{
    if (text.isEmpty())
        return QDateTime();
    QDateTime when = QDateTime::fromString(text, Qt::ISODate);
    return when;
}

} // namespace

QString recentFilesPath()
{
    QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    if (data.isEmpty())
        data = QDir::homePath() + QStringLiteral("/.local/share");
    return data + QStringLiteral("/recently-used.xbel");
}

QVector<RecentFile> recentFiles(int limit)
{
    QVector<RecentFile> files;

    QFile list(recentFilesPath());
    if (!list.open(QIODevice::ReadOnly | QIODevice::Text))
        return files; // no list on this machine: no recent files, not an error

    QXmlStreamReader xml(&list);
    QString href;
    QString title;
    QDateTime visited;
    QDateTime modified;

    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement()) {
            if (xml.name() == QLatin1String("bookmark")) {
                href.clear();
                title.clear();
                visited = QDateTime();
                modified = QDateTime();
                const QXmlStreamAttributes attributes = xml.attributes();
                href = attributes.value(QLatin1String("href")).toString();
                visited = parseWhen(attributes.value(QLatin1String("visited")).toString());
                modified = parseWhen(attributes.value(QLatin1String("modified")).toString());
            } else if (xml.name() == QLatin1String("title")) {
                title = xml.readElementText();
            }
        } else if (xml.isEndElement() && xml.name() == QLatin1String("bookmark")) {
            if (href.isEmpty())
                continue;
            const QUrl url(href);
            if (!url.isLocalFile())
                continue;
            const QString path = url.toLocalFile();
            if (path.isEmpty() || !QFileInfo::exists(path))
                continue;
            RecentFile entry;
            entry.path = path;
            entry.name = title.isEmpty() ? QFileInfo(path).fileName() : title;
            entry.used = visited.isValid() ? visited : modified;
            files.append(entry);
        }
    }

    // Newest first. A list entry with no time at all sorts last rather than
    // being dropped: the machine said it was used, it just did not say when.
    std::stable_sort(files.begin(), files.end(), [](const RecentFile &a, const RecentFile &b) {
        return a.used > b.used;
    });

    QVector<RecentFile> unique;
    QStringList seen;
    for (const RecentFile &file : files) {
        if (seen.contains(file.path))
            continue;
        seen.append(file.path);
        unique.append(file);
        if (limit > 0 && unique.size() >= limit)
            break;
    }
    return unique;
}

} // namespace sakhr
