#include "core/sessionaction.h"

#include <QProcess>
#include <QStandardPaths>
#include <QStringList>

namespace sakhr {
namespace {

// The locker this session has, if any. swaylock on Wayland, i3lock on X11, and
// the older ones for machines that carry them.
QString locker()
{
    for (const char *candidate : {"swaylock", "i3lock", "xlock", "xscreensaver-command"}) {
        const QString found = QStandardPaths::findExecutable(QString::fromLatin1(candidate));
        if (!found.isEmpty()) {
            if (QString::fromLatin1(candidate) == QLatin1String("xscreensaver-command"))
                return found + QStringLiteral(" -lock");
            return found;
        }
    }
    return QString();
}

} // namespace

QString sessionActionName(SessionAction action)
{
    switch (action) {
    case SessionAction::Lock:
        return QStringLiteral("قفل");
    case SessionAction::Shutdown:
        return QStringLiteral("إغلاق النظام");
    case SessionAction::Reboot:
        return QStringLiteral("إعادة التشغيل");
    }
    return QString();
}

QString sessionCommand(SessionAction action)
{
    // logind first: it is the session's own authority, it asks polkit, and it
    // takes every other session on the machine with it, which is what a person
    // pressing "shut down" means.
    const QString loginctl = QStandardPaths::findExecutable(QStringLiteral("loginctl"));
    if (!loginctl.isEmpty()) {
        switch (action) {
        case SessionAction::Lock:
            return loginctl + QStringLiteral(" lock-session");
        case SessionAction::Shutdown:
            return loginctl + QStringLiteral(" poweroff");
        case SessionAction::Reboot:
            return loginctl + QStringLiteral(" reboot");
        }
    }

    if (action == SessionAction::Lock) {
        const QString lock = locker();
        if (!lock.isEmpty())
            return lock;
    }

    const QString systemctl = QStandardPaths::findExecutable(QStringLiteral("systemctl"));
    if (!systemctl.isEmpty()) {
        switch (action) {
        case SessionAction::Shutdown:
            return systemctl + QStringLiteral(" poweroff");
        case SessionAction::Reboot:
            return systemctl + QStringLiteral(" reboot");
        case SessionAction::Lock:
            break;
        }
    }

    // Alpine and other OpenRC machines: the plain tools, when nothing above is
    // there. Still the machine's own command, never a raw kill of init.
    switch (action) {
    case SessionAction::Shutdown: {
        const QString poweroff = QStandardPaths::findExecutable(QStringLiteral("poweroff"));
        if (!poweroff.isEmpty())
            return poweroff;
        break;
    }
    case SessionAction::Reboot: {
        const QString reboot = QStandardPaths::findExecutable(QStringLiteral("reboot"));
        if (!reboot.isEmpty())
            return reboot;
        break;
    }
    case SessionAction::Lock:
        break;
    }
    return QString();
}

bool runSessionAction(SessionAction action, QString *error)
{
    const QString command = sessionCommand(action);
    if (command.isEmpty()) {
        if (error)
            *error = QStringLiteral("مفيش أداة على الجهاز ده تنفّذ %1").arg(sessionActionName(action));
        return false;
    }
    const QStringList parts = command.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        if (error)
            *error = QStringLiteral("الأمر فاضي");
        return false;
    }
    if (!QProcess::startDetached(parts.first(), parts.mid(1))) {
        if (error)
            *error = QStringLiteral("مش قادر أشغّل %1").arg(parts.first());
        return false;
    }
    return true;
}

} // namespace sakhr
