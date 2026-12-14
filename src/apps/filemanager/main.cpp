#include <QApplication>
#include <QFileSystemWatcher>
#include <QCommandLineParser>
#include <QIcon>

#include <cstdio>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QLineEdit>
#include <QThread>
#include <QTimer>

#include "chrome.h"
#include "core/assets.h"
#include "core/theme.h"
#include "filemanagerwindow.h"
#include "iconview.h"
#include "selftest.h"
#include "tokens.h"

namespace {

using sakhr::fm::FileManagerWindow;
using sakhr::fm::FileIconView;
using sakhr::fm::tokens::defaultWindowHeight;
using sakhr::fm::tokens::defaultWindowWidth;

QString optionValue(int argc, char *argv[], const QString &name)
{
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == name)
            return QString::fromLocal8Bit(argv[i + 1]);
    }
    return QString();
}

// The widget's own painting. The window's rounded corners must stay
// transparent, so its background is left out; a dialog is a plain rectangle and
// wants its palette background drawn, or the grid shows through it.
QPixmap grabWidget(QWidget *widget, bool withBackground = false)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget->render(&painter, QPoint(), QRegion(),
                   withBackground ? (QWidget::DrawWindowBackground | QWidget::DrawChildren)
                                  : QWidget::DrawChildren);
    painter.end();
    return QPixmap::fromImage(image);
}

// The concept's window shadow: 0 20px 46px rgba(0,0,0,.55).
void drawWindowShadow(QPainter &painter, const QRect &rect, int radius)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int step = 26; step >= 1; --step) {
        painter.setBrush(QColor(0, 0, 0, 7));
        const QRect box = rect.adjusted(-step, -step + 20, step, step + 20);
        painter.drawRoundedRect(box, radius + step, radius + step);
    }
    painter.restore();
}

// The desktop the window sits on: flat #000000 (bg-body / screen-bg), with his
// emblem behind everything at full strength, 700x700 on the 1600x900 design
// screen and centred. The frame is smaller than the design screen, so the
// emblem is scaled with the screen's width.
void fillDesktop(QImage &frame)
{
    frame.fill(QColor(0x00, 0x00, 0x00));
    const auto wallpaper = sakhr::assets::wallpaper();
    if (wallpaper.isNull())
        return;
    const int side = qRound(700.0 * frame.width() / 1600.0);
    const QPixmap emblem =
        wallpaper.pixmap.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QPainter painter(&frame);
    painter.drawPixmap(QPoint((frame.width() - emblem.width()) / 2,
                              (frame.height() - emblem.height()) / 2),
                       emblem);
}

bool waitForListing(FileManagerWindow &window, const QString &name = QString())
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 8000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        if (name.isEmpty() ? window.itemCount() > 0 : window.itemNames().contains(name))
            return true;
        QThread::msleep(15);
    }
    return false;
}

// "1024x768"
QSize parseSize(const QString &text)
{
    const QStringList parts = text.split(QLatin1Char('x'), Qt::SkipEmptyParts);
    if (parts.size() != 2)
        return QSize();
    return QSize(parts.at(0).toInt(), parts.at(1).toInt());
}

struct FrameOptions
{
    QString output;
    QSize size{1024, 768};
    QSize window{defaultWindowWidth, defaultWindowHeight};
    QString path;
    QString select;
    QString search;
    QString secondTab;
    bool deleteDialog = false;
};

int captureFrame(const FrameOptions &options)
{
    FileManagerWindow window;
    window.resize(options.window);
    window.show();
    QCoreApplication::processEvents();

    if (!options.path.isEmpty()) {
        const QByteArray local = options.path.toUtf8();
        window.browseTo(Fm::FilePath::fromPathStr(local.constData()));
    }
    if (!waitForListing(window, options.select))
        qWarning("sakhr-filemanager: the folder did not list in time");

    if (!options.secondTab.isEmpty()) {
        const QByteArray local = options.secondTab.toUtf8();
        window.openTab(Fm::FilePath::fromPathStr(local.constData()));
        waitForListing(window);
    }

    if (!options.select.isEmpty())
        window.iconView()->selectFile(options.select);
    if (!options.search.isEmpty())
        window.navigation()->searchEdit()->setText(options.search);
    QCoreApplication::processEvents();
    QThread::msleep(120);
    QCoreApplication::processEvents();

    QImage frame(options.size, QImage::Format_ARGB32_Premultiplied);
    fillDesktop(frame);

    QRect geometry(QPoint(0, 0), options.window);
    geometry.moveCenter(QPoint(options.size.width() / 2, options.size.height() / 2));

    QPainter painter(&frame);
    drawWindowShadow(painter, geometry, sakhr::fm::tokens::radiusWindow);
    painter.drawPixmap(geometry.topLeft(), grabWidget(&window));

    if (options.deleteDialog) {
        QMessageBox *box = window.createDeleteConfirmation(1);
        box->show();
        QCoreApplication::processEvents();
        QRect boxGeometry(QPoint(0, 0), box->size());
        boxGeometry.moveCenter(geometry.center());
        drawWindowShadow(painter, boxGeometry, sakhr::fm::tokens::radiusWindow);
        painter.drawPixmap(boxGeometry.topLeft(), grabWidget(box, true));
        box->hide();
        delete box;
    }
    painter.end();

    const bool saved = frame.save(options.output);
    if (!saved)
        qWarning("sakhr-filemanager: could not write %s", qUtf8Printable(options.output));
    else
        qInfo("frame %s: %dx%d, window %dx%d, %d items, %s", qUtf8Printable(options.output),
              frame.width(), frame.height(), options.window.width(), options.window.height(),
              window.itemCount(), qUtf8Printable(window.displayPath()));
    return saved ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    // The self-test owns a sandbox home, so the places, the trash and the MIME
    // config all live inside the test's own directory. This has to happen
    // before QApplication, because Qt caches the standard paths.
    // A frame can be taken against a stand-in home, so the shot shows a folder
    // with something in it instead of the build machine's empty one.
    const QString standInHome = optionValue(argc, argv, QStringLiteral("--home"));
    if (!standInHome.isEmpty()) {
        const QByteArray home = standInHome.toUtf8();
        qputenv("HOME", home);
        qputenv("XDG_CONFIG_HOME", home + "/.config");
        qputenv("XDG_DATA_HOME", home + "/.local/share");
        qputenv("XDG_CACHE_HOME", home + "/.cache");
        QDir().mkpath(standInHome + QStringLiteral("/.config"));
    }

    const QString selftestRoot = optionValue(argc, argv, QStringLiteral("--selftest"));
    if (!selftestRoot.isEmpty()) {
        const QByteArray home = (selftestRoot + QStringLiteral("/home")).toUtf8();
        qputenv("HOME", home);
        qputenv("XDG_CONFIG_HOME", home + "/.config");
        qputenv("XDG_DATA_HOME", home + "/.local/share");
        qputenv("XDG_CACHE_HOME", home + "/.cache");
        qputenv("XDG_RUNTIME_DIR", (selftestRoot + QStringLiteral("/run")).toUtf8());
        qputenv("QT_QPA_PLATFORM", "offscreen");
        QDir().mkpath(selftestRoot + QStringLiteral("/run"));
    }

    // A build machine has no display, and a screenshot does not need one.
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-filemanager"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("Sakhr"));
    sakhr::fm::applyLightDefaults(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral(
        "مدير ملفات صخر: our window, on the libfm-qt engine."));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption pathOption(QStringLiteral("path"),
                                        QStringLiteral("Folder to open first."),
                                        QStringLiteral("dir"));
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"), QStringLiteral("Render one frame to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption sizeOption(QStringLiteral("size"),
                                        QStringLiteral("Frame size, WxH."),
                                        QStringLiteral("size"), QStringLiteral("1024x768"));
    const QCommandLineOption windowOption(QStringLiteral("window-size"),
                                          QStringLiteral("Window size, WxH."),
                                          QStringLiteral("size"),
                                          QStringLiteral("780x452"));
    const QCommandLineOption selectOption(QStringLiteral("select"),
                                          QStringLiteral("Select this name before capturing."),
                                          QStringLiteral("name"));
    const QCommandLineOption searchOption(QStringLiteral("search"),
                                          QStringLiteral("Type this into the search box."),
                                          QStringLiteral("text"));
    const QCommandLineOption secondTabOption(
        QStringLiteral("second-tab"),
        QStringLiteral("Open a second tab at this folder before capturing."),
        QStringLiteral("dir"));
    const QCommandLineOption deleteOption(
        QStringLiteral("with-delete-dialog"),
        QStringLiteral("Draw the permanent-delete confirmation over the window."));
    const QCommandLineOption homeOption(
        QStringLiteral("home"),
        QStringLiteral("Use this directory as HOME (for a frame with files in it)."),
        QStringLiteral("dir"));
    const QCommandLineOption selftestOption(
        QStringLiteral("selftest"), QStringLiteral("Run the headless behaviour check in this dir."),
        QStringLiteral("dir"));
    // The icon the entry names has to resolve, or the panel and the start menu
    // draw the neutral mark. Asked of the installed tree, where XDG_DATA_DIRS
    // points at the prefix the files went into.
    const QCommandLineOption iconCheckOption(
        QStringLiteral("icon-check"),
        QStringLiteral("Exit 0 when this theme icon resolves, 1 when it does not."),
        QStringLiteral("name"));

    parser.addOption(pathOption);
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.addOption(windowOption);
    parser.addOption(selectOption);
    parser.addOption(searchOption);
    parser.addOption(secondTabOption);
    parser.addOption(deleteOption);
    parser.addOption(homeOption);
    parser.addOption(selftestOption);
    parser.addOption(iconCheckOption);
    parser.process(app);

    if (parser.isSet(iconCheckOption)) {
        const QString name = parser.value(iconCheckOption);
        // A themed icon reports no sizes of its own, so the honest question is
        // whether it can produce a picture at the size the panel asks for.
        // The theme lookup needs its search path, and a bare environment (a CI
        // container, `env -i`) gives Qt none: build it from XDG_DATA_DIRS and
        // the standard data dirs, each with /icons under it.
        QStringList roots = qEnvironmentVariable("XDG_DATA_DIRS")
                                .split(QLatin1Char(':'), Qt::SkipEmptyParts);
        roots += QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
        roots << QStringLiteral("/usr/local/share") << QStringLiteral("/usr/share");
        QStringList iconPaths;
        for (const QString &root : roots) {
            const QString path = root + QStringLiteral("/icons");
            if (!iconPaths.contains(path))
                iconPaths.append(path);
        }
        QIcon::setThemeSearchPaths(iconPaths);
        // hicolor explicitly: the ambient theme on a runner can be a name that
        // is not installed, and then the lookup answers "missing" for an icon
        // that is there.
        QIcon::setThemeName(QStringLiteral("hicolor"));
        const QIcon icon = QIcon::fromTheme(name);
        const QPixmap picture = icon.pixmap(32, 32);
        const bool found = !icon.isNull() && !picture.isNull();
        std::printf("%s: %s\n", qUtf8Printable(name), found ? "found" : "missing");
        return found ? 0 : 1;
    }

    if (parser.isSet(selftestOption))
        return sakhr::fm::runSelfTest(parser.value(selftestOption));

    if (parser.isSet(screenshotOption)) {
        FrameOptions options;
        options.output = parser.value(screenshotOption);
        options.size = parseSize(parser.value(sizeOption));
        options.window = parseSize(parser.value(windowOption));
        options.path = parser.value(pathOption);
        options.select = parser.value(selectOption);
        options.search = parser.value(searchOption);
        options.secondTab = parser.value(secondTabOption);
        options.deleteDialog = parser.isSet(deleteOption);
        if (!options.size.isValid() || !options.window.isValid()) {
            qWarning("sakhr-filemanager: --size and --window-size want WxH");
            return 2;
        }
        return captureFrame(options);
    }

    FileManagerWindow window;
    window.resize(defaultWindowWidth, defaultWindowHeight);
    if (parser.isSet(pathOption)) {
        const QByteArray local = parser.value(pathOption).toUtf8();
        window.browseTo(Fm::FilePath::fromPathStr(local.constData()));
    }
    window.show();

    // The theme and the wallpaper are the person's, and the Settings app writes
    // them from another process. The window watches the file and repaints, so a
    // colour chosen there lands here without closing and reopening the window:
    // the token table is a set of references, so a repaint is the whole change.
    // The path is built here rather than through SettingsStore: including that
    // header in this file fails to compile ("'signals' does not name a type"),
    // because something in the libfm-qt headers this file pulls in leaves the Qt
    // keyword macros unusable. The path is the one SettingsStore::configFilePath
    // returns, and the theme reads the file itself.
    const QString configPath =
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/sakhr/settings.conf");
    QFileSystemWatcher themeWatch;
    themeWatch.addPath(configPath);
    QObject::connect(&themeWatch, &QFileSystemWatcher::fileChanged, &window,
                     [&themeWatch, &window](const QString &path) {
                         sakhr::theme::applyAppearanceFromSettings();
                         if (!themeWatch.files().contains(path))
                             themeWatch.addPath(path);
                         for (QWidget *widget : QApplication::allWidgets())
                             widget->update();
                         window.update();
                     });

    return app.exec();
}
