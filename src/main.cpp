#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDebug>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QProcess>
#include <QScreen>
#include <QStandardPaths>
#include <QTextStream>
#include <QVector>

#include <QFileInfo>

#include "core/hijricalendar.h"
#include "core/launcher.h"
#include "core/shortcuts.h"
#include "core/settingsstore.h"
#include "core/sessionaction.h"
#include "core/shellipc.h"
#include "core/superkeygrab.h"
#include "core/theme.h"
#include "core/windowlist.h"
#include "desktop/desktopwindow.h"
#include "panel/calendar.h"
#include "panel/confirm.h"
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
    const QCommandLineOption pinOption(
        QStringLiteral("pin"),
        QStringLiteral("Pin a command to the first free slot of the task bar, then exit. "
                       "The bar's own menu writes the same store; the build uses this one."),
        QStringLiteral("command"));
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
    const QCommandLineOption sessionDryRun(
        QStringLiteral("session-dry-run"),
        QStringLiteral("Print the command this machine would run for a session action "
                       "(lock, poweroff, reboot) and exit. The build uses it."),
        QStringLiteral("action"));
    const QCommandLineOption launchDryRun(
        QStringLiteral("launch-dry-run"),
        QStringLiteral("Print the command an application resolves to and exit. The build uses it."),
        QStringLiteral("entry"));
    const QCommandLineOption launchOption(
        QStringLiteral("launch"),
        QStringLiteral("Start an application from a .desktop entry or a command line, then exit."),
        QStringLiteral("entry"));
    const QCommandLineOption sizeOption(
        QStringLiteral("size"),
        QStringLiteral("Capture size, WxH."),
        QStringLiteral("size"),
        QStringLiteral("1024x768"));

    parser.addOption(toggleMenu);
    parser.addOption(pinOption);
    parser.addOption(launchDryRun);
    parser.addOption(sessionDryRun);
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
    parser.addOption(sizeOption);
    parser.process(app);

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
    if (parser.isSet(sessionDryRun)) {
        const QString action = parser.value(sessionDryRun);
        SessionAction chosen;
        if (action == QLatin1String("lock"))
            chosen = SessionAction::Lock;
        else if (action == QLatin1String("poweroff"))
            chosen = SessionAction::Shutdown;
        else if (action == QLatin1String("reboot"))
            chosen = SessionAction::Reboot;
        else {
            QTextStream(stderr) << "sakhr-shell: not a session action: " << action << Qt::endl;
            return 2;
        }
        const QString command = sessionCommand(chosen);
        if (command.isEmpty()) {
            QTextStream(stderr) << "sakhr-shell: this machine has no tool for " << action
                                << Qt::endl;
            return 1;
        }
        QTextStream(stdout) << command << Qt::endl;
        return 0;
    }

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

    if (parser.isSet(pinOption)) {
        // The running shell owns the bar, and it is the one that has to notice:
        // writing the store from here leaves its own copy of the settings stale.
        const QString command = QStringLiteral("pin:") + parser.value(pinOption);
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
        qInfo("sakhr-shell: another instance already owns the panel");
        return 0;
    }

    DesktopWindow desktop(size);
    Panel panel(&settings);
    StartMenu menu(&settings);
    QuickSettings quick(&settings);
    CalendarPopup calendar;
    Notice notice;
    Confirm confirm;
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

    // Every session action goes through the same two steps: the question, then
    // the machine's own tool. Nothing powers anything off on the click alone,
    // and a machine with no tool says so on the screen.
    SessionAction pendingSession = SessionAction::Lock;
    auto askSessionAction = [&confirm, &pendingSession](SessionAction action) {
        pendingSession = action;
        confirm.ask(sessionActionName(action),
                    QStringLiteral("هيتم تنفيذ الأمر على الجهاز. تقدر تلغي."));
    };
    QObject::connect(&confirm, &Confirm::confirmed, &app,
                     [&pendingSession, showNotice]() {
        QString error;
        if (!runSessionAction(pendingSession, &error)) {
            qWarning("sakhr-shell: %s did not run: %s",
                     qUtf8Printable(sessionActionName(pendingSession)), qUtf8Printable(error));
            showNotice(sessionActionName(pendingSession), error);
            return;
        }
        qInfo("sakhr-shell: %s sent: %s", qUtf8Printable(sessionActionName(pendingSession)),
              qUtf8Printable(sessionCommand(pendingSession)));
    });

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
                showNotice(QStringLiteral("مش قادر أشغّل %1").arg(target), result.error);
            }
        } else if (command.startsWith(QLatin1String("task:"))) {
            // Win+1..9 runs the command pinned in that slot, the way Windows runs
            // the app in that taskbar place. An empty slot says so.
            const int slot = command.mid(5).toInt() - 1;
            const QString pinned = slot >= 0 ? settings.pinnedCommand(slot) : QString();
            if (pinned.isEmpty()) {
                showNotice(QStringLiteral("مفيش زرار في الخانة %1").arg(slot + 1),
                           QStringLiteral("الخانة دي فاضية في الشريط."));
                return;
            }
            const LaunchResult result = Launcher::launchApplication(pinned);
            if (!result.ok) {
                showNotice(QStringLiteral("مش قادر أشغّل %1").arg(pinned), result.error);
            }
        } else if (command == QLatin1String("lock")) {
            askSessionAction(SessionAction::Lock);
        } else if (command == QLatin1String("screenshot")) {
            qInfo("sakhr-shell: the screenshot tool is not built yet");
        } else if (command == QLatin1String("tools-menu")) {
            // The store's own category, opened as a list: one list, one meaning,
            // and the wording the person already uses.
            const LaunchResult result =
                Launcher::launchApplication(QStringLiteral("sakhr-store --category أدوات النظام"));
            if (!result.ok) {
                qWarning("sakhr-shell: the tools list did not open: %s",
                         qUtf8Printable(result.error));
                showNotice(QStringLiteral("مش قادر أفتح أدوات النظام"), result.error);
            }
        } else {
            qWarning("sakhr-shell: no action for shortcut %s", qUtf8Printable(id));
        }
    };

    ipc.setStateProvider([&menu, &quick, &panel, &calendar, &notice, &confirm]() {
        return QStringLiteral("menu=%1 quick=%2 calendar=%3 month=%4 results=%5 notice=%6 %7 "
                              "recent=%8 confirm=%9")
            .arg(menu.isVisible() ? 1 : 0)
            .arg(quick.isVisible() ? 1 : 0)
            .arg(calendar.isVisible() ? 1 : 0)
            .arg(calendar.describe())
            .arg(menu.resultCount())
            .arg(notice.isVisible() ? 1 : 0)
            .arg(panel.describe())
            .arg(menu.recentCount())
            .arg(confirm.isVisible() ? QStringLiteral("1") : QStringLiteral("0"))
            + QLatin1Char(' ') + menu.recentGeometry();
    });

    QObject::connect(&ipc, &ShellIpc::commandReceived, &menu, [&](const QString &command) {
        if (command.startsWith(QLatin1String("pin:"))) {
            emit panel.pinRequested(command.mid(4));
        } else if (command.startsWith(QLatin1String("shortcut:")))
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
                     [askSessionAction](PowerAction action) {
        switch (action) {
        case PowerAction::Shutdown:
            askSessionAction(SessionAction::Shutdown);
            break;
        case PowerAction::Reboot:
            askSessionAction(SessionAction::Reboot);
            break;
        case PowerAction::Lock:
            askSessionAction(SessionAction::Lock);
            break;
        }
    });
    QObject::connect(&menu, &StartMenu::appActivated, &app, [showNotice](const QString &id) {
        const LaunchResult result = Launcher::launchApplication(id);
        if (!result.ok) {
            qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(id),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("مش قادر أشغّل %1").arg(id), result.error);
        }
    });
    // The network mark opens the Settings app's own network page: the page
    // already reads the machine, and the shell does not keep a second copy of it.
    QObject::connect(&panel, &Panel::networkRequested, &app, [showNotice]() {
        const LaunchResult result = Launcher::launchApplication(
            QStringLiteral("sakhr-settings --page الشبكة"));
        if (!result.ok) {
            qWarning("sakhr-shell: the network page did not open: %s", qUtf8Printable(result.error));
            showNotice(QStringLiteral("مش قادر أفتح صفحة الشبكة"), result.error);
        }
    });
    // Pinning puts the program in the first free slot, and says so when there is
    // none: two slots is what the bar has, and a silent refusal would look like
    // a click that did nothing.
    QObject::connect(&panel, &Panel::pinRequested, &app,
                     [&settings, &panel, showNotice](const QString &command) {
        for (int slot = 0; slot < 2; ++slot) {
            if (settings.pinnedCommand(slot).isEmpty()) {
                settings.setPinnedCommand(slot, command);
                panel.refreshPinned();
                return;
            }
        }
        showNotice(QStringLiteral("مفيش خانة فاضية"),
                   QStringLiteral("الزرارين المثبتين مليانين. شيل واحد من الإعدادات الأول."));
    });
    QObject::connect(&panel, &Panel::pinnedRequested, &app,
                     [showNotice](const QString &command) {
        const LaunchResult result = Launcher::launchApplication(command);
        if (!result.ok) {
            qWarning("sakhr-shell: pinned %s did not start: %s", qUtf8Printable(command),
                     qUtf8Printable(result.error));
            showNotice(QStringLiteral("مش قادر أشغّل %1").arg(command), result.error);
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
            showNotice(QStringLiteral("مش قادر أفتح %1").arg(QFileInfo(path).fileName()),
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
            showNotice(QStringLiteral("مش قادر أفتح %1").arg(label), result.error);
        }
    });

    SuperKeyGrab superKey;
    if (!capture) {
        const QString platform = QGuiApplication::platformName();
        if (platform.startsWith(QLatin1String("xcb"))) {
            QString error;
            // The session's window manager owns the Windows key; the shell only
            // takes the combos it does not bind (src/core/superkeygrab.h).
            if (superKey.install(&error, false)) {
                QObject::connect(&superKey, &SuperKeyGrab::superPressed, &app,
                                 [&runShortcut]() { runShortcut(QStringLiteral("win")); });
                QObject::connect(&superKey, &SuperKeyGrab::shortcutTriggered, &app,
                                 runShortcut);
            }
            else
                qWarning("sakhr-shell: Super key grab unavailable (%s)", qUtf8Printable(error));
        } else {
            qInfo("sakhr-shell: %s session - the compositor binds Super to "
                  "`sakhr-shell --toggle-menu`",
                  qUtf8Printable(platform));
        }
    }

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
