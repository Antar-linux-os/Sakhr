#include "core/windowlist.h"

#include <QDebug>

#ifdef SAKHR_HAVE_X11
#include <X11/Xatom.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

#include <unistd.h>
#endif

namespace sakhr {
namespace {

#ifdef SAKHR_HAVE_X11

// One connection, kept open: the panel asks for the list twice a second, and
// opening a display that often is wasteful on the machines this is for.
Display *display()
{
    static Display *cached = nullptr;
    if (!cached)
        cached = XOpenDisplay(nullptr);
    return cached;
}

Atom atom(const char *name)
{
    return XInternAtom(display(), name, False);
}

QVector<quintptr> windowIds(Window root)
{
    QVector<quintptr> ids;
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char *data = nullptr;
    const Atom clientList = atom("_NET_CLIENT_LIST");
    if (XGetWindowProperty(display(), root, clientList, 0, 4096, False, XA_WINDOW, &type,
                           &format, &count, &after, &data) == Success
        && data) {
        const auto *windows = reinterpret_cast<Window *>(data);
        for (unsigned long i = 0; i < count; ++i)
            ids.append(static_cast<quintptr>(windows[i]));
        XFree(data);
    }
    return ids;
}

QString titleOf(Window window)
{
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char *data = nullptr;

    // Any type, not UTF8_STRING: a window that set its title as STRING is still
    // a window with a title, and asking for UTF8_STRING alone made an Arabic
    // title read as no title at all, which is how a button ended up saying the
    // program's class instead of what is open.
    if (XGetWindowProperty(display(), window, atom("_NET_WM_NAME"), 0, 1024, False,
                           AnyPropertyType, &type, &format, &count, &after, &data)
            == Success
        && data) {
        const QByteArray bytes(reinterpret_cast<const char *>(data), int(count));
        XFree(data);
        const QString title = (type == atom("UTF8_STRING")) ? QString::fromUtf8(bytes)
                                                             : QString::fromLatin1(bytes);
        if (!title.isEmpty())
            return title;
    }

    // The old title property, in whatever encoding the application chose:
    // Latin-1, COMPOUND_TEXT or UTF-8, and an Arabic title is almost always one
    // of the last two. Xutf8TextPropertyToTextList is the only reading that
    // handles all three, so it is asked first and the raw bytes are the last
    // resort.
    XTextProperty property;
    if (XGetWMName(display(), window, &property) && property.value && property.nitems > 0) {
        char **list = nullptr;
        int count = 0;
        const int converted = Xutf8TextPropertyToTextList(display(), &property, &list, &count);
        if ((converted == Success || converted >= 0) && list && count > 0) {
            const QString title = QString::fromUtf8(list[0]);
            XFreeStringList(list);
            XFree(property.value);
            if (!title.isEmpty())
                return title;
        }
        const QString raw = QString::fromLatin1(reinterpret_cast<const char *>(property.value),
                                                int(property.nitems));
        XFree(property.value);
        if (!raw.isEmpty())
            return raw;
    }
    return QString();
}

bool isHidden(Window window)
{
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char *data = nullptr;
    bool hidden = false;
    if (XGetWindowProperty(display(), window, atom("_NET_WM_STATE"), 0, 64, False, XA_ATOM, &type,
                           &format, &count, &after, &data)
            == Success
        && data) {
        const Atom hiddenAtom = atom("_NET_WM_STATE_HIDDEN");
        const auto *states = reinterpret_cast<Atom *>(data);
        for (unsigned long i = 0; i < count; ++i) {
            if (states[i] == hiddenAtom)
                hidden = true;
        }
        XFree(data);
    }
    return hidden;
}

// _NET_WM_PID, when the client sets it (Qt does). The shell asks for this to
// leave its own surfaces out of the task area: the desktop is a window too, and
// a button that raises the desktop would cover everything.
quintptr windowPid(Window window)
{
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char *data = nullptr;
    quintptr pid = 0;
    if (XGetWindowProperty(display(), window, atom("_NET_WM_PID"), 0, 1, False, XA_CARDINAL, &type,
                           &format, &count, &after, &data)
            == Success
        && data) {
        pid = static_cast<quintptr>(*reinterpret_cast<unsigned long *>(data));
        XFree(data);
    }
    return pid;
}

QString classOf(Window window)
{
    XClassHint hint{};
    QString name;
    if (XGetClassHint(display(), window, &hint)) {
        if (hint.res_class)
            name = QString::fromUtf8(hint.res_class);
        if (hint.res_name)
            XFree(hint.res_name);
        if (hint.res_class)
            XFree(hint.res_class);
    }
    return name.toLower();
}

quintptr activeWindow()
{
    Atom type = None;
    int format = 0;
    unsigned long count = 0;
    unsigned long after = 0;
    unsigned char *data = nullptr;
    quintptr active = 0;
    if (XGetWindowProperty(display(), DefaultRootWindow(display()), atom("_NET_ACTIVE_WINDOW"), 0, 1,
                           False, XA_WINDOW, &type, &format, &count, &after, &data)
            == Success
        && data) {
        active = static_cast<quintptr>(*reinterpret_cast<Window *>(data));
        XFree(data);
    }
    return active;
}

void sendRootMessage(Window window, const char *message, long data0, long data1)
{
    XEvent event{};
    event.xclient.type = ClientMessage;
    event.xclient.window = window;
    event.xclient.message_type = atom(message);
    event.xclient.format = 32;
    event.xclient.data.l[0] = data0;
    event.xclient.data.l[1] = data1;
    event.xclient.data.l[2] = 0;
    XSendEvent(display(), DefaultRootWindow(display()), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &event);
    XFlush(display());
}

#endif

} // namespace

bool WindowList::available()
{
#ifdef SAKHR_HAVE_X11
    return display() != nullptr;
#else
    return false;
#endif
}

QVector<WindowInfo> WindowList::windows()
{
    QVector<WindowInfo> out;
#ifdef SAKHR_HAVE_X11
    if (!display())
        return out;
    const quintptr active = activeWindow();
    const quintptr self = static_cast<quintptr>(getpid());
    for (quintptr id : windowIds(DefaultRootWindow(display()))) {
        if (windowPid(static_cast<Window>(id)) == self)
            continue; // the shell's own surfaces are not the user's windows
        WindowInfo info;
        info.id = id;
        info.title = titleOf(static_cast<Window>(id));
        info.wmClass = classOf(static_cast<Window>(id));
        info.active = (id == active);
        info.hidden = isHidden(static_cast<Window>(id));
        // A button tells people what is open, so the title comes first. A window
        // with no title yet falls back to its own program name, and only a window
        // that answers with neither gets a generic word: "a window" says nothing
        // a person can use.
        if (info.title.isEmpty())
            info.title = info.wmClass;
        if (info.title.isEmpty())
            info.title = QStringLiteral("نافذة");
        out.append(info);
    }
#endif
    return out;
}

void WindowList::activate(quintptr id)
{
#ifdef SAKHR_HAVE_X11
    if (!display() || !id)
        return;
    // 2 is "from a pager", which is what a task button is.
    sendRootMessage(static_cast<Window>(id), "_NET_ACTIVE_WINDOW", 2, CurrentTime);
#endif
}

void WindowList::close(quintptr id)
{
#ifdef SAKHR_HAVE_X11
    if (!display() || !id)
        return;
    sendRootMessage(static_cast<Window>(id), "_NET_CLOSE_WINDOW", CurrentTime, 2);
#endif
}

void WindowList::minimise(quintptr id)
{
#ifdef SAKHR_HAVE_X11
    if (!display() || !id)
        return;
    XIconifyWindow(display(), static_cast<Window>(id), DefaultScreen(display()));
    XFlush(display());
#endif
}

} // namespace sakhr
