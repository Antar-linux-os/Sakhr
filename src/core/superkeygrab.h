#pragma once

#include <QHash>
#include <QObject>
#include <QString>

class QSocketNotifier;

namespace sakhr {

// The bare Super (Windows) key on an X11 session.
//
// Wayland gives global keys to the compositor, not to clients, so there is
// nothing to grab there: sakhr-session binds Super to `sakhr-shell --toggle-menu`
// in labwc's rc.xml instead (data/labwc/rc.xml). On X11 the shell grabs Super on
// its own and the session file is not involved.
//
// Super on its own and Super with the letters and digits the shell owns are
// grabbed. Super with the arrow keys is left to the window manager, so snap and
// maximise keep working.
class SuperKeyGrab : public QObject
{
    Q_OBJECT

public:
    explicit SuperKeyGrab(QObject *parent = nullptr);
    ~SuperKeyGrab() override;

    // Returns false and fills *error when the grab is not available here
    // (no X11, no DISPLAY, or another client already owns the key).
    //
    // grabBareSuper is false in a session: the window manager owns the Windows
    // key there (PLAN.md section 5), and taking it in the shell would stop
    // Super+arrow from ever reaching the window manager. The shell still takes
    // its own combos, which the window manager does not bind.
    bool install(QString *error, bool grabBareSuper = true);

signals:
    void superPressed();
    // One of the rows in Shortcuts that this class owns, by id ("win-e").
    void shortcutTriggered(const QString &id);

private:
    void drain();

    quintptr m_display = 0;
    int m_keycode = 0;
    // keycode -> shortcut id, for the combos the shell grabs.
    QHash<int, QString> m_combos;
    QSocketNotifier *m_notifier = nullptr;
};

} // namespace sakhr
