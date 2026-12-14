#include "core/superkeygrab.h"

#include <QDebug>
#include <QSocketNotifier>

#include <array>

#ifdef SAKHR_HAVE_X11
#include <X11/Xlib.h>
#include <X11/keysym.h>

namespace {
// XGrabKey reports a conflict asynchronously, so the grab has to be followed by
// a sync and an error trap: when the window manager already owns the key, the
// shell must back off instead of silently taking it and breaking the
// compositor's own Super bindings.
bool g_grabConflict = false;

int grabErrorHandler(Display *, XErrorEvent *event)
{
    if (event->error_code == BadAccess)
        g_grabConflict = true;
    return 0;
}
} // namespace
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

bool SuperKeyGrab::install(QString *error, bool grabBareSuper)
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

    XErrorHandler previousHandler = XSetErrorHandler(grabErrorHandler);
    auto conflicts = [display]() {
        XSync(display, False);
        const bool conflicted = g_grabConflict;
        g_grabConflict = false;
        return conflicted;
    };

    if (grabBareSuper) {
        for (unsigned int mask : modifiers) {
            XGrabKey(display, keycode, mask, root, False, GrabModeAsync, GrabModeAsync);
        }
    }
    // If the window manager owns Super, leave it alone: on X11 the compositor
    // owns the global keys (PLAN.md section 5), and taking the key here would
    // break every Super+arrow and Super+letter binding it has.
    const bool superOwnedElsewhere = !grabBareSuper || conflicts();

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
        if (!conflicts())
            m_combos.insert(comboCode, QString::fromLatin1(combo.id));
    }
    XSetErrorHandler(previousHandler);

    m_display = reinterpret_cast<quintptr>(display);
    m_keycode = superOwnedElsewhere ? 0 : keycode;
    if (superOwnedElsewhere)
        qInfo("sakhr-shell: the window manager owns Super; the shell keeps only its combos");


    m_notifier = new QSocketNotifier(ConnectionNumber(display), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, &SuperKeyGrab::drain);
    return true;
#else
    if (error)
        *error = QStringLiteral("built without X11 support");
    return false;
#endif
}

bool SuperKeyGrab::retrySuperGrab(QString *error)
{
#ifdef SAKHR_HAVE_X11
    auto *display = reinterpret_cast<Display *>(m_display);
    if (!display) {
        if (error)
            *error = QStringLiteral("no X display");
        return false;
    }
    const int keycode = XKeysymToKeycode(display, XK_Super_L);
    if (!keycode) {
        if (error)
            *error = QStringLiteral("no Super_L keycode on this keyboard map");
        return false;
    }
    const Window root = DefaultRootWindow(display);
    const unsigned int modifiers[] = {0, LockMask, Mod2Mask, LockMask | Mod2Mask};

    XErrorHandler previousHandler = XSetErrorHandler(grabErrorHandler);
    g_grabConflict = false;
    for (unsigned int mask : modifiers)
        XGrabKey(display, keycode, mask, root, False, GrabModeAsync, GrabModeAsync);
    XSync(display, False);
    const bool conflicted = g_grabConflict;
    g_grabConflict = false;
    XSetErrorHandler(previousHandler);

    if (conflicted) {
        if (error)
            *error = QStringLiteral("another client holds Super");
        return false;
    }
    m_keycode = keycode;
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
        if (event.type == KeyRelease) {
            if (event.xkey.keycode == m_keycode)
                emit superReleased();
            continue;
        }
        if (event.type != KeyPress)
            continue;
        // The grab is the only reason this connection sees a key at all, so
        // say which key arrived: a press that never shows up here is a
        // different failure from a press that arrives and does nothing.
        qInfo("sakhr-shell: grabbed key press keycode=%d", int(event.xkey.keycode));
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
