#pragma once

#include <QString>
#include <QVector>

namespace sakhr {

// One open window, as the panel needs it: an id it can act on, a title to show,
// and whether it is the one on top or hidden.
struct WindowInfo
{
    quintptr id = 0;
    QString title;
    QString wmClass;   // the window's own class, for the bar's icon
    bool active = false;
    bool hidden = false;
};

// The open windows the panel lists. On X11 this is EWMH: _NET_CLIENT_LIST for
// the list, _NET_ACTIVE_WINDOW for the one on top, _NET_WM_STATE_HIDDEN for a
// minimised window.
//
// Wayland is a named gap: labwc speaks wlr-foreign-toplevel-management, not
// EWMH, and a client for it is not written yet. On Wayland windows() returns
// nothing and the panel says so in the bar instead of pretending to be alive.
class WindowList
{
public:
    static bool available();
    static QVector<WindowInfo> windows();

    // Raise and focus a window, or minimise it.
    static void activate(quintptr id);
    static void minimise(quintptr id);
    // Asks the window to close, the way a title bar's close button does: the
    // application is told, not killed.
    static void close(quintptr id);
};

} // namespace sakhr
