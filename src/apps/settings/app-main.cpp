#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QThread>

#include <cstdio>

#include "core/assets.h"
#include "core/settingsstore.h"
#include "core/theme.h"
#include "pages.h"
#include "selftest.h"
#include "settingswindow.h"
#include "tokens.h"
#include "ui/frame.h"

namespace {

using sakhr::settings::SettingsWindow;

QString optionValue(int argc, char *argv[], const QString &name)
{
    for (int i = 1; i + 1 < argc; ++i) {
        if (QString::fromLocal8Bit(argv[i]) == name)
            return QString::fromLocal8Bit(argv[i + 1]);
    }
    return QString();
}

// The window's own painting. Its rounded corners must stay transparent, so its
// background is left to the widget itself.
QPixmap grabWidget(QWidget *widget)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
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

// The desktop the window sits on: flat #000000 with his emblem behind
// everything, 700x700 on the 1600x900 design screen and centred, the same as
// the file manager's frames.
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
    QSize window{sakhr::settings::tokens::windowWidth, sakhr::settings::tokens::windowHeight};
    int page = 1; // المظهر
};

int captureFrame(const FrameOptions &options)
{
    SettingsWindow window;
    window.resize(options.window);
    window.showCategory(options.page);
    window.show();
    window.setFocus();
    QCoreApplication::processEvents();
    QThread::msleep(120);
    QCoreApplication::processEvents();

    QImage frame(options.size, QImage::Format_ARGB32_Premultiplied);
    fillDesktop(frame);

    QRect geometry(QPoint(0, 0), options.window);
    geometry.moveCenter(QPoint(options.size.width() / 2, options.size.height() / 2));

    QPainter painter(&frame);
    drawWindowShadow(painter, geometry, sakhr::settings::tokens::radiusWindow);
    painter.drawPixmap(geometry.topLeft(), grabWidget(&window));
    painter.end();

    const bool saved = frame.save(options.output);
    if (!saved)
        qWarning("sakhr-settings: could not write %s", qUtf8Printable(options.output));
    else
        qInfo("frame %s: %dx%d, window %dx%d, page %s", qUtf8Printable(options.output),
              frame.width(), frame.height(), options.window.width(), options.window.height(),
              qUtf8Printable(window.categoryLabel(options.page)));
    return saved ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    // A frame or a test can run against a stand-in home, so nothing writes into
    // the real one. This has to happen before QApplication, because Qt caches
    // the standard paths.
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
    QApplication::setApplicationName(QStringLiteral("sakhr-settings"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setOrganizationName(QStringLiteral("Sakhr"));
    sakhr::ui::applyLightDefaults(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("إعدادات صخر: our window, writing the shell's own settings."));
    parser.addHelpOption();
    parser.addVersionOption();

    const QCommandLineOption pageOption(QStringLiteral("page"),
                                        QStringLiteral("Category to open: index or Arabic name."),
                                        QStringLiteral("page"));
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"), QStringLiteral("Render one frame to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption sizeOption(QStringLiteral("size"),
                                        QStringLiteral("Frame size, WxH."),
                                        QStringLiteral("size"), QStringLiteral("1024x768"));
    const QCommandLineOption windowOption(QStringLiteral("window-size"),
                                          QStringLiteral("Window size, WxH."),
                                          QStringLiteral("size"),
                                          QStringLiteral("%1x%2")
                                              .arg(sakhr::settings::tokens::windowWidth)
                                              .arg(sakhr::settings::tokens::windowHeight));
    const QCommandLineOption homeOption(
        QStringLiteral("home"),
        QStringLiteral("Use this directory as HOME (for a frame or a test)."),
        QStringLiteral("dir"));
    const QCommandLineOption selftestOption(
        QStringLiteral("selftest"), QStringLiteral("Run the headless behaviour check in this dir."),
        QStringLiteral("dir"));
    // The panel's probe writes a pinned key without driving the window: the key
    // is the contract between the two apps, so the probe needs a way to set it
    // that goes through the same accessor the page uses.
    const QCommandLineOption setPinnedOption(
        QStringLiteral("set-pinned"),
        QStringLiteral("Write a panel button: <slot>=<command>, an empty command clears it."),
        QStringLiteral("slot=command"));
    const QCommandLineOption getPinnedOption(
        QStringLiteral("get-pinned"), QStringLiteral("Print a panel button's command and exit."),
        QStringLiteral("slot"));

    parser.addOption(pageOption);
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.addOption(windowOption);
    parser.addOption(homeOption);
    parser.addOption(selftestOption);
    parser.addOption(setPinnedOption);
    parser.addOption(getPinnedOption);
    parser.process(app);

    if (parser.isSet(setPinnedOption) || parser.isSet(getPinnedOption)) {
        sakhr::SettingsStore store;
        if (parser.isSet(getPinnedOption)) {
            const int slot = parser.value(getPinnedOption).toInt();
            std::printf("%s\n", qUtf8Printable(store.pinnedCommand(slot)));
            return 0;
        }
        const QString spec = parser.value(setPinnedOption);
        const int equals = spec.indexOf(QLatin1Char('='));
        if (equals < 0) {
            std::fprintf(stderr, "sakhr-settings: --set-pinned wants <slot>=<command>\n");
            return 2;
        }
        bool ok = false;
        const int slot = spec.left(equals).toInt(&ok);
        if (!ok || slot < 0) {
            std::fprintf(stderr, "sakhr-settings: the slot has to be a number\n");
            return 2;
        }
        store.setPinnedCommand(slot, spec.mid(equals + 1));
        return 0;
    }

    if (parser.isSet(selftestOption))
        return sakhr::settings::runSelfTest(parser.value(selftestOption));

    int page = 1;
    if (parser.isSet(pageOption)) {
        const QString value = parser.value(pageOption);
        bool numeric = false;
        const int index = value.toInt(&numeric);
        if (numeric) {
            page = index;
        } else {
            SettingsWindow probe;
            for (int i = 0; i < probe.categoryCount(); ++i) {
                if (probe.categoryLabel(i) == value) {
                    page = i;
                    break;
                }
            }
        }
    }

    if (parser.isSet(screenshotOption)) {
        FrameOptions options;
        options.output = parser.value(screenshotOption);
        options.size = parseSize(parser.value(sizeOption));
        options.window = parseSize(parser.value(windowOption));
        options.page = page;
        if (!options.size.isValid() || !options.window.isValid()) {
            qWarning("sakhr-settings: --size and --window-size want WxH");
            return 2;
        }
        return captureFrame(options);
    }

    SettingsWindow window;
    window.resize(sakhr::settings::tokens::windowWidth, sakhr::settings::tokens::windowHeight);
    window.showCategory(page);
    window.show();
    return app.exec();
}
