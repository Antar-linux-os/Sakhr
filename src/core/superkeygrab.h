#pragma once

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
// Only Super with no other modifier is grabbed, so Super+arrow and Super+letter
// keep working for the window manager.
class SuperKeyGrab : public QObject
{
    Q_OBJECT

public:
    explicit SuperKeyGrab(QObject *parent = nullptr);
    ~SuperKeyGrab() override;

    // Returns false and fills *error when the grab is not available here
    // (no X11, no DISPLAY, or another client already owns the key).
    bool install(QString *error);

signals:
    void superPressed();

private:
    void drain();

    quintptr m_display = 0;
    int m_keycode = 0;
    QSocketNotifier *m_notifier = nullptr;
};

} // namespace sakhr
