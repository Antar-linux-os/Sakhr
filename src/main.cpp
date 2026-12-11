#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDebug>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QScreen>
#include <QTextStream>
#include <QVector>

#include "core/launcher.h"
#include "core/settingsstore.h"
#include "core/shellipc.h"
#include "core/superkeygrab.h"
#include "core/theme.h"
#include "desktop/desktopwindow.h"
#include "panel/panel.h"
#include "quicksettings/quicksettings.h"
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

// --version, --help and --screenshot must work with no display attached: a
// build machine and an SSH session both run the binary without one.
bool worksWithoutDisplay(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        const QLatin1String arg(argv[i]);
        if (arg == QLatin1String("--version") || arg == QLatin1String("-v")
            || arg == QLatin1String("--help") || arg == QLatin1String("-h")
            || arg == QLatin1String("--screenshot"))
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
    const QCommandLineOption withQuick(
        QStringLiteral("with-quick"),
        QStringLiteral("Open the quick settings before capturing."));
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
    parser.addOption(launchDryRun);
    parser.addOption(launchOption);
    parser.addOption(toggleQuick);
    parser.addOption(screenshot);
    parser.addOption(withMenu);
    parser.addOption(withQuick);
    parser.addOption(sizeOption);
    parser.process(app);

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

    if (parser.isSet(launchOption)) {
        const LaunchResult result = Launcher::launchApplication(parser.value(launchOption));
        if (!result.ok) {
            QTextStream(stderr) << "sakhr-shell: " << result.error << Qt::endl;
            return 1;
        }
        return 0;
    }

    if (parser.isSet(toggleMenu) || parser.isSet(toggleQuick)) {
        const QString command = parser.isSet(toggleMenu) ? QStringLiteral("toggle-menu")
                                                         : QStringLiteral("toggle-quick");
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
    menu.setCaptureMode(capture);
    quick.setCaptureMode(capture);

    desktop.setGeometry(0, 0, size.width(), size.height());
    panel.setGeometry(0, size.height() - settings.panelHeight(), size.width(), settings.panelHeight());

    const int menuRightEdge = desktop.iconColumnRect().left() + desktop.x();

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

    QObject::connect(&panel, &Panel::startButtonClicked, &menu, toggleMenuPopup);
    QObject::connect(&panel, &Panel::quickSettingsRequested, &quick, toggleQuickPopup);
    QObject::connect(&ipc, &ShellIpc::commandReceived, &menu, [&](const QString &command) {
        if (command == QLatin1String("toggle-menu"))
            toggleMenuPopup();
        else if (command == QLatin1String("toggle-quick"))
            toggleQuickPopup();
    });
    QObject::connect(&menu, &StartMenu::powerActionRequested, &app, [](PowerAction action) {
        // Milestone 2 wires this to logind. Until then it only records the ask.
        qInfo("sakhr-shell: session action %d requested, not wired to logind yet",
              static_cast<int>(action));
    });
    QObject::connect(&menu, &StartMenu::appActivated, &app, [](const QString &id) {
        const LaunchResult result = Launcher::launchApplication(id);
        if (!result.ok)
            qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(id),
                     qUtf8Printable(result.error));
    });
    QObject::connect(&desktop, &DesktopWindow::iconActivated, &app,
                     [](const QString &label, const QString &command) {
        const LaunchResult result = Launcher::launchApplication(command);
        if (!result.ok)
            qWarning("sakhr-shell: %s did not start: %s", qUtf8Printable(label),
                     qUtf8Printable(result.error));
    });

    SuperKeyGrab superKey;
    if (!capture) {
        const QString platform = QGuiApplication::platformName();
        if (platform.startsWith(QLatin1String("xcb"))) {
            QString error;
            if (superKey.install(&error))
                QObject::connect(&superKey, &SuperKeyGrab::superPressed, &menu, toggleMenuPopup);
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
        QCoreApplication::processEvents();

        const QImage frame = composeFrame(size, desktop, panel, {&menu, &quick});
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
