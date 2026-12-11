#include "core/superkeygrab.h"

#include <QSocketNotifier>

#ifdef SAKHR_HAVE_X11
#include <X11/Xlib.h>
#include <X11/keysym.h>
#endif

namespace sakhr {

SuperKeyGrab::SuperKeyGrab(QObject *parent)
    : QObject(parent)
{
}

SuperKeyGrab::~SuperKeyGrab()
{
#ifdef SAKHR_HAVE_X11
    if (m_display) {
        auto *display = reinterpret_cast<Display *>(m_display);
        if (m_keycode)
            XUngrabKey(display, m_keycode, 0, DefaultRootWindow(display));
        XCloseDisplay(display);
    }
#endif
}

bool SuperKeyGrab::install(QString *error)
{
#ifdef SAKHR_HAVE_X11
    Display *display = XOpenDisplay(nullptr);
    if (!display) {
        if (error)
            *error = QStringLiteral("no X display");
        return false;
    }

    const int keycode = XKeysymToKeycode(display, XK_Super_L);
    if (!keycode) {
        if (error)
            *error = QStringLiteral("no Super_L keycode on this keyboard map");
        XCloseDisplay(display);
        return false;
    }

    const Window root = DefaultRootWindow(display);
    // Grab both plain Super and Super with CapsLock/NumLock latched.
    const unsigned int modifiers[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};
    for (unsigned int mask : modifiers) {
        XGrabKey(display, keycode, mask, root, False, GrabModeAsync, GrabModeAsync);
    }
    XSync(display, False);

    m_display = reinterpret_cast<quintptr>(display);
    m_keycode = keycode;

    m_notifier = new QSocketNotifier(ConnectionNumber(display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &SuperKeyGrab::drain);
    return true;
#else
    if (error)
        *error = QStringLiteral("built without X11 support");
    return false;
#endif
}

void SuperKeyGrab::drain()
{
#ifdef SAKHR_HAVE_X11
    auto *display = reinterpret_cast<Display *>(m_display);
    if (!display)
        return;
    while (XPending(display) > 0) {
        XEvent event;
        XNextEvent(display, &event);
        if (event.type == KeyPress && event.xkey.keycode == m_keycode)
            emit superPressed();
    }
#endif
}

} // namespace sakhr
