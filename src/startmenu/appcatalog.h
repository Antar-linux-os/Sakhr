#pragma once

#include <QString>
#include <QVector>

namespace sakhr {

struct AppEntry
{
    QString id;   // the .desktop file name, unique per app
    QString name; // Arabic name when the entry has one
    QString exec;
};

// The applications the start menu lists: the .desktop files this machine has.
// Nothing is hardcoded; when a machine carries no entries at all the menu falls
// back to the shell's own six shortcuts so it is never empty.
class AppCatalog
{
public:
    static QVector<AppEntry> load();
    static QVector<AppEntry> fallback();
};

} // namespace sakhr
