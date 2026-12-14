#include "core/shortcuts.h"

#include <QStringList>

namespace sakhr {
namespace {

// The rows of PLAN.md section 5, in its order, with the status column the
// roadmap asks for: "bound" (it works and the probe checks the effect),
// "stub" (the shell runs the action, the application it starts is not built
// yet), "app" (the shortcut belongs to the application, and our own
// applications arrive in week 3), "none" (no equivalent in this release).
Shortcut row(const char *id, const char *keys, const char *action, const char *owner,
             const char *state)
{
    Shortcut s;
    s.id = QString::fromUtf8(id);
    s.keys = QString::fromUtf8(keys);
    s.action = QString::fromUtf8(action);
    s.owner = QString::fromUtf8(owner);
    s.state = QString::fromUtf8(state);
    return s;
}

} // namespace

// ---- when a row flips from "stub" to "bound" -------------------------------
//
// Not when the application appears in this tree. Three things, all of them true
// at once: the application is installed in the image, the name the shell launches
// is the name that exists there, and someone has booted the image as antar and
// pressed the keys and got the window. The store taught us the cost of the other
// rule: it was in the tree for a week while the image did not have it, and the
// launcher pointed at a name that was not there.
//
// The commit that flips a row carries the walk: which image, which keys, which
// window. A row that has not been walked stays "stub", and the shortcuts page in
// settings says «لسه مش متبني» beside it.
QVector<Shortcut> Shortcuts::all()
{
    return {
        row("win", "Win", "toggle-menu", "shell", "bound"),
        row("win-e", "Win+E", "launch sakhr-files", "shell", "stub"),
        row("win-d", "Win+D", "show-desktop", "compositor", "bound"),
        row("win-l", "Win+L", "lock the session", "shell", "bound"),
        row("win-s", "Win+S", "focus-search", "shell", "bound"),
        row("win-i", "Win+I", "launch sakhr-settings", "shell", "stub"),
        row("win-a", "Win+A", "toggle-quick", "shell", "bound"),
        row("win-x", "Win+X", "tools-menu", "shell", "stub"),
        row("win-1..9", "Win+1..9", "run the pinned task", "shell", "bound"),
        row("win-arrows", "Win+arrows", "snap, maximise, restore", "compositor", "bound"),
        row("alt-tab", "Alt+Tab", "next-window", "compositor", "bound"),
        row("win-tab", "Win+Tab", "task view", "none", "none"),
        row("win-shift-s", "Win+Shift+S", "screenshot area", "none", "none"),
        row("win-v", "Win+V", "clipboard history", "none", "none"),
        row("win-p", "Win+P", "project to a second screen", "none", "none"),
        row("alt-f4", "Alt+F4", "close-window", "compositor", "bound"),
        row("ctrl-shift-esc", "Ctrl+Shift+Esc", "launch sakhr-tasks", "shell", "stub"),
        row("print", "PrintScreen", "screenshot", "shell", "stub"),
        row("lang-alt-shift", "Alt+Shift", "next-layout", "xkb", "bound"),
        row("lang-ctrl-shift", "Ctrl+Shift", "next-layout", "xkb", "bound"),
        row("lang-win-space", "Win+Space", "next-layout", "shell", "bound"),
        row("app-clipboard", "Ctrl+C / X / V / A / Z", "the application's own", "app", "app"),
        row("app-delete", "Delete", "trash", "app", "app"),
        row("app-shift-delete", "Shift+Delete", "delete for good", "app", "app"),
        row("app-rename", "F2", "rename", "app", "app"),
        row("app-new-folder", "Ctrl+Shift+N", "new folder", "app", "app"),
        row("app-properties", "Alt+Enter", "properties", "app", "app"),
        row("app-refresh", "F5", "refresh", "app", "app"),
        row("app-find", "Ctrl+F", "find", "app", "app"),
    };
}

QVector<Shortcut> Shortcuts::owned()
{
    QVector<Shortcut> out;
    for (const Shortcut &s : all()) {
        if (s.owner == QLatin1String("shell") && s.state != QLatin1String("none"))
            out.append(s);
    }
    return out;
}

QString Shortcuts::commandFor(const QString &id)
{
    if (id == QLatin1String("win"))
        return QStringLiteral("toggle-menu");
    if (id == QLatin1String("win-a"))
        return QStringLiteral("toggle-quick");
    if (id == QLatin1String("win-s"))
        return QStringLiteral("focus-search");
    if (id == QLatin1String("win-e"))
        return QStringLiteral("launch:sakhr-files");
    if (id == QLatin1String("win-i"))
        return QStringLiteral("launch:sakhr-settings");
    if (id == QLatin1String("ctrl-shift-esc"))
        return QStringLiteral("launch:sakhr-tasks");
    if (id == QLatin1String("win-x"))
        return QStringLiteral("tools-menu");
    if (id == QLatin1String("win-l"))
        return QStringLiteral("lock");
    if (id == QLatin1String("print"))
        return QStringLiteral("screenshot");
    if (id == QLatin1String("win-1..9"))
        return QStringLiteral("task:1");
    if (id.startsWith(QLatin1String("win-")) && id.size() == 5 && id.at(4).isDigit())
        return QStringLiteral("task:") + id.mid(4);
    if (id.startsWith(QLatin1String("lang-")))
        return QStringLiteral("next-layout");
    return QString();
}

} // namespace sakhr
