#include "core/superkeygrab.h"

#include <QSocketNotifier>

#include <array>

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
        for (auto it = m_combos.constBegin(); it != m_combos.constEnd(); ++it)
            XUngrabKey(display, it.key(), Mod4Mask, DefaultRootWindow(display));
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

    // The combos the shell owns. Super+arrows is deliberately absent: those are
    // the window manager's, and grabbing them here would kill snap and maximise.
    struct Combo
    {
        KeySym sym;
        const char *id;
    };
    const std::array<Combo, 16> combos = {{
        {XK_e, "win-e"}, {XK_s, "win-s"}, {XK_i, "win-i"}, {XK_a, "win-a"},
        {XK_x, "win-x"}, {XK_l, "win-l"}, {XK_space, "lang-win-space"},
        {XK_1, "win-1"}, {XK_2, "win-2"}, {XK_3, "win-3"}, {XK_4, "win-4"},
        {XK_5, "win-5"}, {XK_6, "win-6"}, {XK_7, "win-7"}, {XK_8, "win-8"},
        {XK_9, "win-9"},
    }};
    for (const Combo &combo : combos) {
        const int comboCode = XKeysymToKeycode(display, combo.sym);
        if (!comboCode)
            continue;
        for (unsigned int mask : modifiers) {
            XGrabKey(display, comboCode, mask | Mod4Mask, root, False, GrabModeAsync,
                     GrabModeAsync);
        }
        m_combos.insert(comboCode, QString::fromLatin1(combo.id));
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
        if (event.type != KeyPress)
            continue;
        if (event.xkey.keycode == m_keycode) {
            emit superPressed();
            continue;
        }
        const auto combo = m_combos.constFind(event.xkey.keycode);
        if (combo != m_combos.constEnd())
            emit shortcutTriggered(combo.value());
    }
#endif
}

} // namespace sakhr
