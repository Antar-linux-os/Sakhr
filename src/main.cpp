#include <QApplication>
#include <QFileSystemWatcher>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDebug>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QFile>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScreen>
#include <QTimer>
#include <QStandardPaths>
#include <QTextStream>
#include <QVector>

#include <functional>
#include <memory>

#include <QFileInfo>

#include "core/hijricalendar.h"
#include "core/launcher.h"
#include "core/shortcuts.h"
#include "core/settingsstore.h"
#include "core/shellipc.h"
#include "core/superkeygrab.h"
#include "core/theme.h"
#include "core/windowlist.h"
#include "desktop/desktopwindow.h"
#include "panel/calendar.h"
#include "panel/notice.h"
#include "panel/panel.h"
#include "quicksettings/quicksettings.h"
#include "startmenu/appcatalog.h"
#include "startmenu/startmenu.h"

using namespace sakhr;

namespace {

QSize parseSize(const QString &value)
{
    const QStringList parts = value.split(QLatin1Char('x'), Qt::SkipEmptyParts);
    if (parts.size() != 2)
        return QSize(1024, 768);
    const int width = parts.at(0).toInt();
    const int height = parts.at(1).toInt();
    if (width < 320 || height < 240)
        return QSize(1024, 768);
    return QSize(width, height);
}

// One frame of the whole shell, for the CI smoke test and for screenshots in
// the repository. Every surface grabs itself, so this is the real rendering and
// not a mock-up.
QImage composeFrame(const QSize &size, DesktopWindow &desktop, Panel &panel,
                    const QVector<QWidget *> &popups)
{
    QImage frame(size, QImage::Format_ARGB32_Premultiplied);
    frame.fill(theme::background());

    QPainter painter(&frame);
    painter.drawPixmap(desktop.pos(), desktop.grab());
    for (QWidget *popup : popups) {
        if (popup && popup->isVisible())
            painter.drawPixmap(popup->pos(), popup->grab());
    }
    painter.drawPixmap(panel.pos(), panel.grab());
    painter.end();
    return frame;
}

// The keyboard has more than one layout: swap their order and let the X server
// apply it, which is what setxkbmap -query then reports.
void cycleKeyboardLayout()
{
    QProcess query;
    query.start(QStringLiteral("setxkbmap"), {QStringLiteral("-query")});
    if (!query.waitForFinished(1500)) {
        qWarning("sakhr-shell: setxkbmap -query did not answer");
        return;
    }
    const QString output = QString::fromUtf8(query.readAllStandardOutput());
    QString layout;
    for (const QString &line : output.split(QLatin1Char('\n'))) {
        if (line.startsWith(QLatin1String("layout:")))
            layout = line.mid(7).trimmed();
    }
    if (layout.isEmpty()) {
        qWarning("sakhr-shell: no keyboard layout to switch");
        return;
    }
    QStringList parts = layout.split(QLatin1Char(','));
    if (parts.size() > 1) {
        const QString first = parts.takeFirst();
        parts.append(first);
    }
    const QString next = parts.join(QLatin1Char(','));
    if (QProcess::execute(QStringLiteral("setxkbmap"), {QStringLiteral("-layout"), next}) != 0) {
        qWarning("sakhr-shell: setxkbmap refused the layout %s", qUtf8Printable(next));
        return;
    }
    qInfo("sakhr-shell: keyboard layout -> %s", qUtf8Printable(next));
}

// --version, --help and --screenshot must work with no display attached: a
// build machine and an SSH session both run the binary without one.
bool worksWithoutDisplay(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        const QLatin1String arg(argv[i]);
        if (arg == QLatin1String("--version") || arg == QLatin1String("-v")
            || arg == QLatin1String("--help") || arg == QLatin1String("-h")
            || arg == QLatin1String("--screenshot") || arg == QLatin1String("--apps-dump")
            || arg == QLatin1String("--weak-mode") || arg == QLatin1String("--hijri"))
            return true;
    }
    return false;
}

} // namespace

int main(int argc, char *argv[])
{
    // SAKHR_OFFSCREEN=1 is the switch the walkthrough and the measurements use:
    // it renders with no display attached, the way the build does.
    if (!qEnvironmentVariableIsEmpty("SAKHR_OFFSCREEN") && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && worksWithoutDisplay(argc, argv))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-shell"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("Sakhr"));
    theme::applyApplicationDefaults(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Sakhr - the desktop shell for AntarLinuxOS"));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption toggleMenu(
        QStringLiteral("toggle-menu"),
        QStringLiteral("Open or close the start menu of the shell that is already running."));
    const QCommandLineOption toggleQuick(
        QStringLiteral("toggle-quick"),
        QStringLiteral("Open or close the quick settings of the running shell."));
    const QCommandLineOption screenshot(
        QStringLiteral("screenshot"),
        QStringLiteral("Render one frame of the shell to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption withMenu(
        QStringLiteral("with-menu"),
        QStringLiteral("Open the start menu before capturing."));
    const QCommandLineOption toggleCalendar(
        QStringLiteral("toggle-calendar"),
        QStringLiteral("Open or close the calendar of the running shell."));
    const QCommandLineOption withCalendar(
        QStringLiteral("with-calendar"),
        QStringLiteral("Open the calendar before capturing."));
    const QCommandLineOption withQuick(
        QStringLiteral("with-quick"),
        QStringLiteral("Open the quick settings before capturing."));
    const QCommandLineOption stateOption(
        QStringLiteral("state"),
        QStringLiteral("Print what the running shell is showing, then exit."));
    const QCommandLineOption commandOption(
        QStringLiteral("command"),
        QStringLiteral("Ask the running shell to run one shortcut id, then exit."),
        QStringLiteral("id"));
    const QCommandLineOption shortcutsDump(
        QStringLiteral("shortcuts-dump"),
        QStringLiteral("Print the shortcut table as TSV, with the resolved action, and exit."));
    const QCommandLineOption weakModeOption(
        QStringLiteral("weak-mode"),
        QStringLiteral("Print weak or normal on stdout and exit 0. The session wrapper asks this "
                       "before it starts a compositor: only normal gets one."));
    const QCommandLineOption hijriOption(
        QStringLiteral("hijri"),
        QStringLiteral("Print the Hijri date the shell would show for this Gregorian date "
                       "(YYYY-MM-DD, default today), and which calendar answered."),
        QStringLiteral("date"));
    const QCommandLineOption noticeOption(
        QStringLiteral("notice"),
        QStringLiteral("Ask the running shell to put a notice on the screen, then exit. "
                       "The text is \"title|body\"."),
        QStringLiteral("text"));
    const QCommandLineOption windowsDump(
        QStringLiteral("windows-dump"),
        QStringLiteral("Print the open windows the bar would show, as TSV, and exit."));
    const QCommandLineOption appsDump(
        QStringLiteral("apps-dump"),
        QStringLiteral("Print the applications the start menu lists as TSV, and exit."));
    const QCommandLineOption launchDryRun(
        QStringLiteral("launch-dry-run"),
        QStringLiteral("Print the command an application resolves to and exit. The build uses it."),
        QStringLiteral("entry"));
    const QCommandLineOption launchOption(
        QStringLiteral("launch"),
        QStringLiteral("Start an application from a .desktop entry or a command line, then exit."),
        QStringLiteral("entry"));
    // What a new process reads from the settings file, in one line. The walk
    // asks this after changing the theme, so "it survived" is a value a fresh
    // process printed rather than a claim about a window that was already open.
    const QCommandLineOption appearanceDump(
        QStringLiteral("appearance-dump"),
        QStringLiteral("Print the appearance a new process reads, and exit."));
    const QCommandLineOption sizeOption(
        QStringLiteral("size"),
        QStringLiteral("Capture size, WxH."),
        QStringLiteral("size"),
        QStringLiteral("1024x768"));

    parser.addOption(toggleMenu);
    parser.addOption(launchDryRun);
    parser.addOption(appsDump);
    parser.addOption(windowsDump);
    parser.addOption(noticeOption);
    parser.addOption(weakModeOption);
    parser.addOption(hijriOption);
    parser.addOption(commandOption);
    parser.addOption(stateOption);
    parser.addOption(shortcutsDump);
    parser.addOption(launchOption);
    parser.addOption(toggleQuick);
    parser.addOption(screenshot);
    parser.addOption(withMenu);
    parser.addOption(withQuick);
    parser.addOption(toggleCalendar);
    parser.addOption(withCalendar);
    parser.addOption(appearanceDump);
    parser.addOption(sizeOption);
    parser.process(app);

    if (parser.isSet(appearanceDump)) {
        const SettingsStore settings;
        QTextStream(stdout)
            << QStringLiteral("appearance_dark=%1 appearance_accent=%2 "
                              "appearance_accent_stored=%3 appearance_wallpaper=%4")
                   .arg(settings.darkMode() ? 1 : 0)
                   .arg(theme::accent().name())
                   .arg(settings.accentColor().isEmpty() ? QStringLiteral("default")
                                                         : settings.accentColor())
                   .arg(settings.wallpaperPath().isEmpty() ? QStringLiteral("emblem")
                                                           : settings.wallpaperPath())
            << Qt::endl;
        return 0;
    }

    // The session wrapper's question, asked before the shell exists: does this
    // machine want a compositor at all? Weak-device mode means none, so the
    // answer comes from the same store the shell reads.
    if (parser.isSet(weakModeOption)) {
        // Read only: asking the machine whether it is weak must never change the
        // machine's settings, so the first-run answer is computed, not written.
        const SettingsStore settings;
        // One word, and 0 either way. An exit code cannot carry this answer: an
        // unknown option exits non-zero too, and the wrapper would read that as
        // "not weak" and start a compositor on exactly the machine that must not
        // have one. The wrapper starts picom only on "normal"; a non-zero exit,
        // an empty line or a word it does not know all mean no compositor.
        QTextStream(stdout) << (settings.weakModeNow() ? QStringLiteral("weak")
                                                      : QStringLiteral("normal"))
                            << Qt::endl;
        return 0;
    }

    // The date the calendar would show, in the calendar it would use, so the
    // build can check the Hijri date against a reference instead of trusting
    // that the platform shipped the calendar we expect.
    if (parser.isSet(hijriOption)) {
        const QString value = parser.value(hijriOption);
        const QDate date = value.isEmpty() ? QDate::currentDate() : QDate::fromString(value, Qt::ISODate);
        if (!date.isValid()) {
            QTextStream(stderr) << "sakhr-shell: not a date: " << value << Qt::endl;
            return 2;
        }
        const HijriDate hijri = hijriDate(date);
        if (!hijri.valid) {
            QTextStream(stderr) << "sakhr-shell: no Hijri date for " << value
                                << " (outside the tables)" << Qt::endl;
            return 2;
        }
        QTextStream out(stdout);
        out << hijriSourceId() << ' ' << hijri.year << '-' << hijri.month << '-' << hijri.day
            << Qt::endl;
        return 0;
    }

    // Both of these resolve through the same Launcher the menu and the icons
    // use, so what the build checks is what a click does.
    if (parser.isSet(launchDryRun)) {
        const LaunchResult result = Launcher::preview(parser.value(launchDryRun));
        QTextStream out(stdout);
        if (!result.ok) {
            out << "error\t" << result.error << Qt::endl;
            return 1;
        }
        out << result.program;
        for (const QString &argument : result.arguments)
            out << '\t' << argument;
        out << Qt::endl;
        return 0;
    }

    if (parser.isSet(windowsDump)) {
        // What the bar would draw, so a probe can say whether a title was read
        // at all instead of judging a button by its label.
        QTextStream out(stdout);
        for (const WindowInfo &window : WindowList::windows())
            out << window.id << '\t' << window.title << '\t' << window.wmClass << '\t'
                << (window.active ? 1 : 0) << Qt::endl;
        return 0;
    }

    if (parser.isSet(appsDump)) {
        QVector<AppEntry> apps = AppCatalog::load();
        if (apps.isEmpty())
            apps = AppCatalog::fallback();
        QTextStream out(stdout);
        for (const AppEntry &entry : apps)
            out << entry.id << '\t' << entry.name << '\t' << entry.exec << Qt::endl;
        return 0;
    }

    if (parser.isSet(launchOption)) {
        const LaunchResult result = Launcher::launchApplication(parser.value(launchOption));
        if (!result.ok) {
            QTextStream(stderr) << "sakhr-shell: " << result.error << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (parser.isSet(shortcutsDump)) {
        QTextStream out(stdout);
        for (const Shortcut &shortcut : Shortcuts::all()) {
            const QString command = Shortcuts::commandFor(shortcut.id);
            QString targetState = QStringLiteral("target-ok");
            if (command.startsWith(QLatin1String("launch:"))) {
                const QString target = command.mid(7);
                if (QStandardPaths::findExecutable(target).isEmpty())
                    targetState = QStringLiteral("target-missing");
            }
            out << shortcut.id << '\t' << shortcut.keys << '\t' << shortcut.action << '\t'
                << shortcut.owner << '\t' << shortcut.state << '\t' << command << '\t'
                << targetState << Qt::endl;
        }
        return 0;
    }

    if (parser.isSet(stateOption)) {
        QString state;
        if (!ShellIpc::queryState(&state)) {
            qWarning("sakhr-shell: no running shell answered; is the session up?");
            return 1;
        }
        QTextStream(stdout) << state << Qt::endl;
        return 0;
    }

    if (parser.isSet(noticeOption)) {
        const QString command = QStringLiteral("notice:") + parser.value(noticeOption);
        if (!ShellIpc::sendCommand(command)) {
            qWarning("sakhr-shell: no running shell answered; is the session up?");
            return 1;
        }
        return 0;
    }

    if (parser.isSet(commandOption)) {
        const QString command = QStringLiteral("shortcut:") + parser.value(commandOption);
        if (!ShellIpc::sendCommand(command)) {
            qWarning("sakhr-shell: no running shell answered; is the session up?");
            return 1;
        }
        return 0;
    }

    if (parser.isSet(toggleMenu) || parser.isSet(toggleQuick) || parser.isSet(toggleCalendar)) {
        const QString command = parser.isSet(toggleMenu)     ? QStringLiteral("toggle-menu")
            : parser.isSet(toggleQuick)                      ? QStringLiteral("toggle-quick")
                                                             : QStringLiteral("toggle-calendar");
        if (!ShellIpc::sendCommand(command)) {
            qWarning("sakhr-shell: no running shell answered; is the session up?");
            return 1;
        }
        return 0;
    }

    const bool capture = parser.isSet(screenshot);

    SettingsStore settings;
    settings.applyFirstRunDefaults();

    QSize size = parseSize(parser.value(sizeOption));
    if (!capture) {
        if (const QScreen *screen = QGuiApplication::primaryScreen())
            size = screen->geometry().size();
    }

    ShellIpc ipc;
    if (!capture && !ipc.listen()) {
        // The shell cannot own the panel. A desktop that stays empty with one line
        // in a log looks broken, so the reason goes on the screen in the shell's own
        // notice surface, and the process still exits non-zero for the session log.
        qWarning("sakhr-shell: cannot own the panel socket %s: %s",
                 qPrintable(ShellIpc::socketPath()), qPrintable(ipc.errorString()));
        Notice failure;
        failure.present(QStringLiteral("صخر لم يبدأ"),
                        QStringLiteral("هناك واجهة تعمل بالفعل في هذه الجلسة، ولم أستطع أخذ الشريط.\n%1\n%2")
                            .arg(ShellIpc::socketPath(), ipc.errorString()));
        QTimer::singleShot(12000, &app, []() { QCoreApplication::quit(); });
        app.exec();
        return 1;
    }

    DesktopWindow desktop(size);
    Panel panel(&settings);
    StartMenu menu(&settings);
    QuickSettings quick(&settings);
    CalendarPopup calendar;
    Notice notice;
    menu.setCaptureMode(capture);
    quick.setCaptureMode(capture);
    calendar.setCaptureMode(capture);

    desktop.setGeometry(0, 0, size.width(), size.height());
    panel.setGeometry(0, size.height() - settings.panelHeight(), size.width(), settings.panelHeight());

    const int menuRightEdge = desktop.iconColumnRect().left() + desktop.x();

    // One way of saying something out loud, used by everything that fails or is
    // not built yet: the words go on the screen, not into the log.
    auto showNotice = [&notice](const QString &title, const QString &body) {
        notice.present(title, body);
    };

    // A live system's user has no password, and slock on a passwordless account
    // is opened by Enter: that is not a lock, and offering it would tell a person
    // their machine is protected when it is not. The live session says so and
    // leaves the button off; an installed system, where the installer set a
    // password, gets the real thing.
    auto liveSession = []() {
        QFile mounts(QStringLiteral("/proc/mounts"));
        if (!mounts.open(QIODevice::ReadOnly | QIODevice::Text))
            return false;
        const QStringList lines = QString::fromUtf8(mounts.readAll()).split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const QStringList fields = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (fields.size() >= 3 && fields.at(1) == QLatin1String("/"))
                return fields.at(2) == QLatin1String("overlay")
                    || fields.at(2) == QLatin1String("squashfs");
        }
        return false;
    };
    const bool noLock = liveSession();
    if (noLock)
        menu.setLockAvailable(false,
            QStringLiteral("النظام الحيّ لا يحتوي كلمة سر، فالقفل لا معنى له هنا. "
                           "بعد التثبيت على القرص وإضافة كلمة سر، يعمل القفل."));

    // Locking is the locker's job, not the shell's: slock is X11, needs no
    // compositor and asks PAM for the password. The shell only starts it.
    auto lockSession = [&showNotice, noLock]() {
        if (noLock) {
            showNotice(QStringLiteral("القفل لا يعمل على النظام الحيّ"),
                       QStringLiteral("النظام الحيّ لا يحتوي كلمة سر، فأي شخص يستطيع فتح القفل. "
                                      "ثبّت على القرص وأضف كلمة سر."));
            return;
        }
        if (QStandardPaths::findExecutable(QStringLiteral("slock")).isEmpty()) {
            showNotice(QStringLiteral("لا يوجد قفل على الجهاز"),
                       QStringLiteral("slock غير مثبَّت. القفل لا يعمل بدونه."));
            return;
        }
        if (!QProcess::startDetached(QStringLiteral("slock"), {}))
            showNotice(QStringLiteral("تعذّر القفل"), QStringLiteral("لم يعمل slock."));
    };

    // The power actions go through logind, never a raw exec of poweroff: it is
    // the session manager that knows whether this user may end the session, and
    // it is what tells every other program on the machine what is happening.
    // Three buttons the same size in a row, one of which stops the machine, is one
    // misclick away from losing whatever was open, and nothing stood between the
    // click and loginctl poweroff. Shutting down and restarting ask first, in the
    // words of the action rather than "are you sure", and the answer that does the
    // destructive thing is not the default. A restart throws away unsaved work
    // exactly as a shutdown does, so both ask. The lock does not: it costs nothing.
    auto confirmThen = [&showNotice](const QString &question, const QString &detail,
                                     const QString &verb, const QString &title) {
        QMessageBox box;
        box.setWindowTitle(question);
        box.setText(question);
        box.setInformativeText(detail);
        box.setIcon(QMessageBox::Question);
        QPushButton *go = box.addButton(verb == QStringLiteral("poweroff")
                                            ? QStringLiteral("إيقاف التشغيل")
                                            : QStringLiteral("إعادة التشغيل"),
                                        QMessageBox::DestructiveRole);
        QPushButton *back = box.addButton(QStringLiteral("إلغاء"), QMessageBox::RejectRole);
        box.setDefaultButton(back);
        box.exec();
        if (box.clickedButton() != go)
            return;
        if (QStandardPaths::findExecutable(QStringLiteral("loginctl")).isEmpty()) {
            showNotice(title, QStringLiteral("loginctl غير موجود على الجهاز."));
            return;
        }
        if (!QProcess::startDetached(QStringLiteral("loginctl"), {verb}))
            showNotice(title, QStringLiteral("لم يقبل loginctl الطلب."));
    };

    auto sessionAction = [&showNotice](const QString &verb, const QString &title) {
        if (QStandardPaths::findExecutable(QStringLiteral("loginctl")).isEmpty()) {
            showNotice(title, QStringLiteral("loginctl غير موجود على الجهاز."));
            return;
        }
        if (!QProcess::startDetached(QStringLiteral("loginctl"), {verb}))
            showNotice(title, QStringLiteral("لم يقبل loginctl الطلب."));
    };


    auto toggleMenuPopup = [&menu, &panel, menuRightEdge]() {
        if (menu.isVisible())
            menu.hide();
        else
            menu.popUp(panel.geometry(), menuRightEdge);
    };
    auto toggleQuickPopup = [&quick, &panel]() {
        if (quick.isVisible())
            quick.hide();
        else
            quick.popUp(panel.geometry());
    };
    auto toggleCalendarPopup = [&calendar, &panel]() {
        if (calendar.isVisible())
            calendar.hide();
        else
            calendar.popUp(panel.geometry());
    };

    QObject::connect(&panel, &Panel::startButtonClicked, &menu, toggleMenuPopup);
    QObject::connect(&panel, &Panel::quickSettingsRequested, &quick, toggleQuickPopup);
    QObject::connect(&panel, &Panel::calendarRequested, &calendar, toggleCalendarPopup);
    // One place turns a shortcut id into an action: the Super grab, the IPC
    // command the compositor calls, and the probe all land here.
    auto runShortcut = [&](const QString &id) {
        // Windows opens the menu on the press and cancels it when a combo
        // follows, so a combo closes the menu before it runs.
        if (id != QLatin1String("win") && id != QLatin1String("win-again") && menu.isVisible())
            menu.hide();

        const QString command = Shortcuts::commandFor(id);
        qInfo("sakhr-shell: shortcut %s -> %s", qUtf8Printable(id), qUtf8Printable(command));

        if (command == QLatin1String("toggle-menu")) {
            toggleMenuPopup();
        } else if (command == QLatin1String("toggle-quick")) {
            toggleQuickPopup();
        } else if (command == QLatin1String("toggle-calendar")) {
            toggleCalendarPopup();
        } else if (command == QLatin1String("focus-search")) {
            if (!menu.isVisible())
                menu.popUp(panel.geometry(), menuRightEdge);
            menu.focusSearch();
        } else if (command == QLatin1String("next-layout")) {
            cycleKeyboardLayout();
        } else if (command.startsWith(QLatin1String("launch:"))) {
            const QString target = command.mid(7);
            const LaunchResult result = Launcher::launchApplication(target);
            if (!result.ok) {
                qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(target),
                         qUtf8Printable(result.error));
                showNotice(QStringLiteral("تعذّر تشغيل %1").arg(target), result.error);
            }
        } else if (command.startsWith(QLatin1String("task:"))) {
            qInfo("sakhr-shell: pinned task %s has no entry yet", qUtf8Printable(command.mid(5)));
        } else if (command == QLatin1String("lock")) {
            lockSession();
        } else if (command == QLatin1String("screenshot")) {
            qInfo("sakhr-shell: the screenshot tool is not built yet");
        } else if (command == QLatin1String("tools-menu")) {
            qInfo("sakhr-shell: the tools menu is not built yet");
        } else {
            qWarning("sakhr-shell: no action for shortcut %s", qUtf8Printable(id));
        }
    };

    ipc.setStateProvider([&menu, &quick, &panel, &calendar, &notice, &desktop]() {
        return QStringLiteral("menu=%1 quick=%2 calendar=%3 month=%4 results=%5 notice=%6 %7 "
                              "recent=%8")
            .arg(menu.isVisible() ? 1 : 0)
            .arg(quick.isVisible() ? 1 : 0)
            .arg(calendar.isVisible() ? 1 : 0)
            .arg(calendar.describe())
            .arg(menu.resultCount())
            .arg(notice.isVisible() ? 1 : 0)
            .arg(panel.describe())
            .arg(menu.recentCount()) + QLatin1Char(' ') + menu.recentGeometry()
            + QLatin1Char(' ') + menu.allAppsGeometry() + QLatin1Char(' ')
            + desktop.describeTiles();
    });

    QObject::connect(&ipc, &ShellIpc::commandReceived, &menu, [&](const QString &command) {
        if (command.startsWith(QLatin1String("shortcut:")))
            runShortcut(command.mid(9));
        else if (command == QLatin1String("toggle-menu"))
            toggleMenuPopup();
        else if (command == QLatin1String("toggle-quick"))
            toggleQuickPopup();
        else if (command == QLatin1String("toggle-calendar"))
            toggleCalendarPopup();
        else if (command.startsWith(QLatin1String("notice:")))
            showNotice(command.mid(7).section(QLatin1Char('|'), 0, 0),
                       command.mid(7).section(QLatin1Char('|'), 1));
        else
            qWarning("sakhr-shell: unknown command %s", qUtf8Printable(command));
    });
    QObject::connect(&menu, &StartMenu::powerActionRequested, &app,
                     [&lockSession, &sessionAction, &confirmThen](PowerAction action) {
        switch (action) {
        case PowerAction::Shutdown:
            confirmThen(QStringLiteral("إيقاف التشغيل؟"),
                        QStringLiteral("سيُغلق كل ما هو مفتوح."),
                        QStringLiteral("poweroff"), QStringLiteral("تعذّر إيقاف التشغيل"));
            break;
        case PowerAction::Reboot:
            confirmThen(QStringLiteral("إعادة التشغيل؟"),
                        QStringLiteral("سيُغلق كل ما هو مفتوح ثم يبدأ النظام من جديد."),
                        QStringLiteral("reboot"), QStringLiteral("تعذّر إعادة التشغيل"));
            break;
        case PowerAction::Lock:
            lockSession();
            break;
        }
    });
    QObject::connect(&menu, &StartMenu::appActivated, &app, [showNotice](const QString &id) {
        const LaunchResult result = Launcher::launchApplication(id);
        if (!result.ok) {
            qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(id),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("تعذّر تشغيل %1").arg(id), result.error);
        }
    });
    // The network mark opens the Settings app's own network page: the page
    // already reads the machine, and the shell does not keep a second copy of it.
    QObject::connect(&panel, &Panel::networkRequested, &app, [showNotice]() {
        const LaunchResult result = Launcher::launchApplication(
            QStringLiteral("sakhr-settings --page الشبكة"));
        if (!result.ok) {
            qWarning("sakhr-shell: the network page did not open: %s", qUtf8Printable(result.error));
            showNotice(QStringLiteral("تعذّر فتح صفحة الشبكة"), result.error);
        }
    });
    QObject::connect(&panel, &Panel::pinnedRequested, &app,
                     [showNotice](const QString &command) {
        const LaunchResult result = Launcher::launchApplication(command);
        if (!result.ok) {
            qWarning("sakhr-shell: pinned %s did not start: %s", qUtf8Printable(command),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("تعذّر تشغيل %1").arg(command), result.error);
        }
    });
    QObject::connect(&panel, &Panel::noticeRequested, &app,
                     [showNotice](const QString &title, const QString &body) {
                         showNotice(title, body);
                     });
    // A recent file opens with the machine's own handler, not with anything the
    // shell guesses at, and a machine without one says so on the screen.
    QObject::connect(&menu, &StartMenu::fileRequested, &app, [showNotice](const QString &path) {
        const LaunchResult result =
            Launcher::launchCommand(QStringLiteral("xdg-open \"%1\"").arg(path));
        if (!result.ok) {
            qWarning("sakhr-shell: %s did not open: %s", qUtf8Printable(path),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("تعذّر فتح %1").arg(QFileInfo(path).fileName()),
                       result.error);
        }
    });
    QObject::connect(&menu, &StartMenu::noticeRequested, &app,
                     [showNotice](const QString &title, const QString &body) {
                         showNotice(title, body);
                     });
    QObject::connect(&desktop, &DesktopWindow::iconActivated, &app,
                     [showNotice](const QString &label, const QString &command) {
        const LaunchResult result = Launcher::launchApplication(command);
        if (!result.ok) {
            qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(label),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("تعذّر فتح %1").arg(label), result.error);
        }
    });

    SuperKeyGrab superKey;
    if (!capture) {
        const QString platform = QGuiApplication::platformName();
        if (platform.startsWith(QLatin1String("xcb"))) {
            // The shell owns the Windows key: the start menu is the shell's, so
            // the key that opens it is the shell's. The session's window manager
            // is configured not to bind it (data/openbox/rc.xml). If another
            // client already holds the key, the grab reports a conflict and the
            // shell keeps only its own combos (src/core/superkeygrab.h).
            //
            // Openbox starts alongside the shell and grabs its own keys as it
            // does, so the first attempt can be refused for a moment and then
            // succeed. Giving up on that first refusal meant the key did nothing
            // for the whole session on some launches and worked on others, which
            // is a race, not a policy: keep asking for a few seconds and only
            // warn when the key is still not ours.
            auto attempts = std::make_shared<int>(0);
            auto grab = std::make_shared<std::function<void()>>();
            *grab = [&superKey, &app, &runShortcut, &menu, &panel, menuRightEdge, attempts, grab]() {
                QString error;
                bool ok = false;
                if (!superKey.hasConnection()) {
                    // First attempt: the combos and the bare key together.
                    const bool connected = superKey.install(&error, true);
                    if (connected) {
                        // The menu opens on the key coming up, not going down.
                        // A Qt::Popup that appears while the key that opened it
                        // is still down is closed again by Qt 60-80 ms later -
                        // the log shows Close before Hide before Deactivate, so
                        // it is not a focus change. Opening on the release takes
                        // away that one cause, and a menu that still goes away on
                        // its own is put back once, with a line in the log.
                        QObject::connect(&superKey, &SuperKeyGrab::superReleased, &app,
                                         [&menu, &panel, menuRightEdge, &runShortcut]() {
                                             runShortcut(QStringLiteral("win"));
                                             QTimer::singleShot(400, &menu, [&menu, &panel, menuRightEdge]() {
                                                 if (menu.isVisible())
                                                     return;
                                                 qInfo("sakhr-shell: menu closed itself right after Super; showing it again");
                                                 menu.popUp(panel.geometry(), menuRightEdge);
                                             });
                                         });
                        QObject::connect(&superKey, &SuperKeyGrab::shortcutTriggered, &app,
                                         runShortcut);
                        ok = superKey.superGrabbed();
                        if (!ok)
                            error = QStringLiteral("another client holds Super");
                    }
                } else {
                    // Later attempts ask for the bare key alone, so a first
                    // attempt that lost it still ends with the key working.
                    ok = superKey.retrySuperGrab(&error);
                }
                if (ok) {
                    qInfo("sakhr-shell: Super key grab ok after %d attempts", *attempts + 1);
                    return;
                }
                if (++*attempts >= 20) {
                    qWarning("sakhr-shell: Super key grab unavailable after %d attempts (%s)",
                             *attempts, qUtf8Printable(error));
                    return;
                }
                QTimer::singleShot(250, &app, *grab);
            };
            (*grab)();
        } else {
            qInfo("sakhr-shell: %s session - the compositor binds Super to "
                  "`sakhr-shell --toggle-menu`",
                  qUtf8Printable(platform));
        }
    }

    // The theme and the wallpaper are the person's, and the Settings app writes
    // them from another process. The shell watches the file and repaints, so a
    // colour or a picture chosen there lands here without a logout.
    auto *themeWatch = new QFileSystemWatcher(&app);
    themeWatch->addPath(SettingsStore::configFilePath());
    QObject::connect(themeWatch, &QFileSystemWatcher::fileChanged, &app,
                     [&desktop, themeWatch](const QString &path) {
        theme::applyAppearanceFromSettings();
        // QSettings replaces the file when it syncs, so the watch has to be
        // re-armed on the path that is there now.
        if (!themeWatch->files().contains(path))
            themeWatch->addPath(path);
        desktop.refreshAppearance();
        for (QWidget *widget : QApplication::allWidgets())
            widget->update();
    });

    desktop.show();
    panel.show();

    if (capture) {
        QCoreApplication::processEvents();
        if (parser.isSet(withMenu))
            menu.popUp(panel.geometry(), menuRightEdge, false);
        if (parser.isSet(withQuick))
            quick.popUp(panel.geometry(), false);
        if (parser.isSet(withCalendar))
            calendar.popUp(panel.geometry(), false);
        QCoreApplication::processEvents();

        const QImage frame = composeFrame(size, desktop, panel, {&menu, &quick, &calendar});
        const QString path = parser.value(screenshot);
        if (!frame.save(path)) {
            qWarning("sakhr-shell: could not write %s", qUtf8Printable(path));
            return 1;
        }
        qInfo("sakhr-shell: wrote %s (%dx%d)", qUtf8Printable(path), size.width(), size.height());
        return 0;
    }

    return app.exec();
}
