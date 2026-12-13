#pragma once

#include <QString>
#include <QVector>

#include "core/framewindow.h"

class QLabel;
class QListWidget;
class QPushButton;

namespace sakhr {

// One item in the trash: the file's name inside files/, where it was deleted
// from (read from its .trashinfo), and when.
struct TrashEntry
{
    QString name;
    QString originalPath;
    QString deletedAt;
};

// سلة المهملات: the freedesktop trash the file manager already deletes into.
//
// Deletes in the file manager go through GIO's trash job, so a deleted file
// lands in ~/.local/share/Trash/files with its original path written into
// ~/.local/share/Trash/info/<name>.trashinfo. Until this window existed there
// was no way to see what had been deleted, put anything back, or empty it: the
// files were in the right place and reachable by nothing.
//
// This window owns no trash of its own and keeps no index. It reads the
// directories the standard defines, and every action it takes is the plain file
// operation a person could do by hand: move the file back to the path in its
// .trashinfo, or delete both files.
class TrashWindow : public FrameWindow
{
    Q_OBJECT

public:
    explicit TrashWindow(QWidget *parent = nullptr);

    // ~/.local/share/Trash, from the standard, not from a path typed here.
    static QString trashRoot();
    static int itemCount();
    // One line for the probe: what is in the trash and where it came from.
    static QString stateLine();

    // Reads the two directories the standard defines. Static, and it builds no
    // widget: the probe asks this question without a window and without a
    // display.
    static QVector<TrashEntry> readEntries();

private:
    void reload();
    void restoreSelected();
    void emptyTrash();
    void updateButtons();

    QListWidget *m_list = nullptr;
    QLabel *m_status = nullptr;
    QPushButton *m_restore = nullptr;
    QPushButton *m_empty = nullptr;
};

} // namespace sakhr
