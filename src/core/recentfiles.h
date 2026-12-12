#pragma once

#include <QDateTime>
#include <QString>
#include <QVector>

namespace sakhr {

// One entry of the machine's own recently-used list.
struct RecentFile
{
    QString path;    // the local file the bookmark points at
    QString name;    // the name the list gives it, or the file's own name
    QDateTime used;  // when it was last opened, when the list says so
};

// The files this machine says were opened recently, newest first. Read from the
// standard recently-used list ($XDG_DATA_HOME/recently-used.xbel), so it is the
// same list every other application on the machine writes to. Entries whose
// file is gone are dropped: a menu row that opens nothing is worse than no row.
QVector<RecentFile> recentFiles(int limit = 8);

// The list's own path, for the message a person gets when there is none.
QString recentFilesPath();

} // namespace sakhr
