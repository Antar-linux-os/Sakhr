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
    // grabBareSuper is true in a session: the start menu is the shell's, so the
    // bare Windows key is the shell's too, and the window manager is configured
    // not to bind it. If another client already holds the key, the grab reports
    // a conflict and the shell keeps only its own combos.
    bool install(QString *error, bool grabBareSuper = true);

    // True once the bare Windows key is ours. install() can succeed with only
    // the combos when another client already holds the bare key, and in that
    // state the key press goes nowhere.
    bool superGrabbed() const { return m_keycode != 0; }
    bool hasConnection() const { return m_display != 0; }

    // Ask again for the bare Windows key on the connection install() opened.
    // The retry has to cover the bare key too: when the first attempt loses it
    // to another client, keeping only the combos leaves the key dead for the
    // whole session.
    bool retrySuperGrab(QString *error);

signals:
    void superPressed();
    // The key came back up. The menu opens here, not on the press: a Qt::Popup
    // that appears while the key is still down is closed again by the release
    // that follows, 56 ms later in the log.
    void superReleased();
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
