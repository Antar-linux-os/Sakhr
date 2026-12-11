#include "core/shortcuts.h"

#include <QStringList>

namespace sakhr {
namespace {

// The table. Every row is a promise the probe keeps: an action that does not
// run is a FAIL in CI, not a line in a document.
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

QVector<Shortcut> Shortcuts::all()
{
    return {
        row("win", "Win", "toggle-menu", "shell", "bound"),
        row("win-again", "Win (second press)", "toggle-menu", "shell", "bound"),
        row("win-combo-cancels", "Win + a letter", "close the menu, then run the combo", "shell", "bound"),
        row("win-e", "Win+E", "launch sakhr-filemanager", "shell", "stub"),
        row("win-s", "Win+S", "focus the menu search", "shell", "bound"),
        row("win-i", "Win+I", "launch sakhr-settings", "shell", "stub"),
        row("win-a", "Win+A", "toggle-quick", "shell", "bound"),
        row("win-x", "Win+X", "open the tools menu", "shell", "stub"),
        row("win-l", "Win+L", "lock the session", "shell", "stub"),
        row("win-1..9", "Win+1..9", "run the pinned task on the panel", "shell", "bound"),
        row("lang-alt-shift", "Alt+Shift", "switch the keyboard layout", "shell", "bound"),
        row("lang-ctrl-shift", "Ctrl+Shift", "switch the keyboard layout", "shell", "bound"),
        row("lang-win-space", "Win+Space", "switch the keyboard layout", "shell", "bound"),
        row("alt-tab", "Alt+Tab", "next window", "compositor", "bound"),
        row("alt-f4", "Alt+F4", "close the window", "compositor", "bound"),
        row("win-left", "Win+Left", "snap the window to the left edge", "compositor", "bound"),
        row("win-right", "Win+Right", "snap the window to the right edge", "compositor", "bound"),
        row("win-up", "Win+Up", "maximise the window", "compositor", "bound"),
        row("win-down", "Win+Down", "restore or minimise the window", "compositor", "bound"),
        row("win-d", "Win+D", "show the desktop", "compositor", "bound"),
        row("win-tab", "Win+Tab", "task view", "none", "none"),
        row("win-shift-s", "Win+Shift+S", "screen snip", "none", "none"),
        row("win-v", "Win+V", "clipboard history", "none", "none"),
        row("win-p", "Win+P", "projection", "none", "none"),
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
    if (id == QLatin1String("win") || id == QLatin1String("win-again")
        || id == QLatin1String("win-combo-cancels"))
        return QStringLiteral("toggle-menu");
    if (id == QLatin1String("win-a"))
        return QStringLiteral("toggle-quick");
    if (id == QLatin1String("win-s"))
        return QStringLiteral("focus-search");
    if (id == QLatin1String("win-e"))
        return QStringLiteral("launch:sakhr-filemanager");
    if (id == QLatin1String("win-i"))
        return QStringLiteral("launch:sakhr-settings");
    if (id == QLatin1String("win-x"))
        return QStringLiteral("tools-menu");
    if (id == QLatin1String("win-l"))
        return QStringLiteral("lock");
    if (id.startsWith(QLatin1String("win-")) && id.size() == 5 && id.at(4).isDigit())
        return QStringLiteral("task:") + id.mid(4);
    if (id.startsWith(QLatin1String("lang-")))
        return QStringLiteral("next-layout");
    return QString();
}

} // namespace sakhr
