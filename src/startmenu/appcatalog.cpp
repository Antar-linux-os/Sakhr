#include "startmenu/appcatalog.h"

#include <QDir>
#include <QFile>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>

namespace sakhr {

QVector<AppEntry> AppCatalog::load()
{
    QVector<AppEntry> apps;
    QStringList seen;

    const QStringList dirs = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    for (const QString &dir : dirs) {
        const QDir applications(dir);
        const QStringList files = applications.entryList({QStringLiteral("*.desktop")}, QDir::Files);
        for (const QString &file : files) {
            QSettings entry(applications.filePath(file), QSettings::IniFormat);
            if (entry.status() != QSettings::NoError)
                continue;

            entry.beginGroup(QStringLiteral("Desktop Entry"));
            if (entry.value(QStringLiteral("Type")).toString() != QLatin1String("Application"))
                continue;
            if (entry.value(QStringLiteral("NoDisplay")).toBool())
                continue;
            if (entry.value(QStringLiteral("Hidden")).toBool())
                continue;

            QString name = entry.value(QStringLiteral("Name[ar]")).toString();
            if (name.isEmpty()) {
                // A bracketed key is not guaranteed to come back from every
                // reader, so the file is read for it directly before falling
                // back to the plain name. An entry with no Arabic name keeps
                // its own, rather than showing an empty row.
                QFile raw(applications.filePath(file));
                if (raw.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    const QStringList lines = QString::fromUtf8(raw.readAll())
                                                  .split(QLatin1Char('\n'));
                    for (const QString &line : lines) {
                        const QString trimmed = line.trimmed();
                        if (!trimmed.startsWith(QLatin1String("Name[ar")))
                            continue;
                        const int close = trimmed.indexOf(QLatin1Char(']'));
                        if (close > 5
                            && trimmed.mid(5, close - 5).startsWith(QLatin1String("ar"))) {
                            name = trimmed.mid(close + 2).trimmed();
                            break;
                        }
                    }
                }
            }
            if (name.isEmpty())
                name = entry.value(QStringLiteral("Name")).toString();
            if (name.isEmpty())
                continue;
            if (seen.contains(name))
                continue;

            AppEntry app;
            app.id = file;
            app.name = name;
            app.exec = entry.value(QStringLiteral("Exec")).toString();
            apps.append(app);
            seen.append(name);
        }
    }

    std::sort(apps.begin(), apps.end(), [](const AppEntry &a, const AppEntry &b) {
        return a.name.localeAwareCompare(b.name) < 0;
    });
    return apps;
}

QVector<AppEntry> AppCatalog::fallback()
{
    const QVector<QPair<QString, QString>> entries = {
        {QStringLiteral("الملفات"), QStringLiteral("sakhr-filemanager")},
        {QStringLiteral("المتصفح"), QStringLiteral("firefox")},
        {QStringLiteral("الموسيقى"), QStringLiteral("audacious")},
        {QStringLiteral("الطرفية"), QStringLiteral("qterminal")},
        {QStringLiteral("الإعدادات"), QStringLiteral("sakhr-settings")},
        {QStringLiteral("المتجر"), QStringLiteral("sakhr-store")},
    };
    QVector<AppEntry> apps;
    for (const auto &entry : entries) {
        AppEntry app;
        app.name = entry.first;
        app.id = entry.second;
        app.exec = entry.second;
        apps.append(app);
    }
    return apps;
}

} // namespace sakhr
