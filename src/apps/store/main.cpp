#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QStandardPaths>
#include <QThread>

#include "core/assets.h"
#include "ui/tokens.h"
#include "core/theme.h"
#include "tokens.h"

#include <cstdio>

#include "core/packages.h"
#include "selftest.h"
#include "storewindow.h"

using namespace sakhr;

namespace {

QPixmap grabWidget(QWidget *widget)
{
    QImage image(widget->size(), QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter painter(&image);
    widget->render(&painter, QPoint(), QRegion(), QWidget::DrawChildren);
    painter.end();
    return QPixmap::fromImage(image);
}

void drawWindowShadow(QPainter &painter, const QRect &rect, int radius)
{
    painter.save();
    painter.setPen(Qt::NoPen);
    for (int step = 26; step >= 1; --step) {
        painter.setBrush(QColor(0, 0, 0, 7));
        painter.drawRoundedRect(rect.adjusted(-step, -step + 20, step, step + 20), radius + step,
                                radius + step);
    }
    painter.restore();
}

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

} // namespace

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-store"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    const QStringList arguments = app.arguments();
    if (arguments.contains(QStringLiteral("--version"))) {
        std::printf("sakhr-store %s (apk: %s)\n", qUtf8Printable(QApplication::applicationVersion()),
                    packages::available() ? qUtf8Printable(packages::tool()) : "none");
        return 0;
    }
    // ---- against a real apk, from a terminal ------------------------------
    //
    // The window's own adapter, run where there is a real package manager and a
    // real repository, so the check reads what apk actually prints instead of
    // what a stand-in was told to print. Every line is prefixed so a job can
    // assert on it, and the mapped sentence is printed beside apk's raw words.
    if (arguments.contains(QStringLiteral("--apk-search"))) {
        const int index = arguments.indexOf(QStringLiteral("--apk-search"));
        const QString term = index + 1 < arguments.size() ? arguments.at(index + 1) : QString();
        std::printf("apk: %s\n",
                    packages::available() ? qUtf8Printable(packages::tool()) : "none");
        QString error;
        const QVector<packages::Package> found = packages::search(term, &error);
        std::printf("search %s: %d result(s)\n", qUtf8Printable(term), int(found.size()));
        for (const packages::Package &package : found)
            std::printf("  %s %s - %s\n", qUtf8Printable(package.name),
                        qUtf8Printable(package.fullVersion()),
                        qUtf8Printable(package.description));
        if (!error.isEmpty()) {
            std::printf("apk said: %s\n", qUtf8Printable(error.simplified()));
            std::printf("the window says: %s\n",
                        qUtf8Printable(store::plainApkError(error)));
            return 2;
        }
        return 0;
    }
    if (arguments.contains(QStringLiteral("--apk-update"))) {
        std::printf("apk: %s\n",
                    packages::available() ? qUtf8Printable(packages::tool()) : "none");
        QString error;
        const bool ok = packages::update(&error, [](const QString &line) {
            std::printf("  | %s\n", qUtf8Printable(line));
        });
        std::fflush(stdout);
        if (!ok) {
            std::printf("apk said: %s\n", qUtf8Printable(error.simplified()));
            std::printf("the window says: %s\n",
                        qUtf8Printable(store::plainApkError(error)));
            return 2;
        }
        std::printf("update result: ok\n");
        return 0;
    }
    if (arguments.contains(QStringLiteral("--apk-probe"))) {
        const int index = arguments.indexOf(QStringLiteral("--apk-probe"));
        const QString name = index + 1 < arguments.size() ? arguments.at(index + 1) : QString();
        std::printf("apk: %s\n",
                    packages::available() ? qUtf8Printable(packages::tool()) : "none");
        std::printf("root: %s\n", packages::elevated() ? "yes" : "no");
        if (name.isEmpty() || !packages::available()) {
            std::printf("PROBE RESULT: failed (no package name, or no apk)\n");
            return 2;
        }
        QString error;
        const QVector<packages::Package> found = packages::search(name, &error);
        std::printf("search %s: %d result(s)\n", qUtf8Printable(name), int(found.size()));
        for (const packages::Package &package : found)
            std::printf("  %s %s - %s\n", qUtf8Printable(package.name),
                        qUtf8Printable(package.fullVersion()),
                        qUtf8Printable(package.description));
        if (!error.isEmpty()) {
            std::printf("apk said: %s\n", qUtf8Printable(error.simplified()));
            std::printf("the window says: %s\n",
                        qUtf8Printable(store::plainApkError(error)));
            std::printf("PROBE RESULT: failed\n");
            return 2;
        }
        const packages::Plan plan = packages::plan(name, &error);
        std::printf("plan: %s\n", qUtf8Printable(plan.packages.join(QStringLiteral(", "))));
        const qint64 size = packages::installedSize(name, &error);
        std::printf("size: %s\n",
                    size < 0 ? "apk did not say" : qUtf8Printable(packages::humanSize(size)));
        std::printf("installed before: %s\n",
                    packages::isInstalled(name) ? "yes" : "no");
        std::printf("install: progress\n");
        const bool installed = packages::install(name, &error, [](const QString &line) {
            std::printf("  | %s\n", qUtf8Printable(line));
        });
        std::fflush(stdout);
        std::printf("install result: %s\n",
                    installed ? "ok" : qUtf8Printable(QStringLiteral("failed: ")
                                                     + store::plainApkError(error)));
        const bool afterInstall = packages::isInstalled(name);
        std::printf("installed after install: %s\n", afterInstall ? "yes" : "no");
        std::printf("remove: progress\n");
        error.clear();
        const bool removed = packages::remove(name, &error, [](const QString &line) {
            std::printf("  | %s\n", qUtf8Printable(line));
        });
        std::fflush(stdout);
        std::printf("remove result: %s\n",
                    removed ? "ok" : qUtf8Printable(QStringLiteral("failed: ")
                                                   + store::plainApkError(error)));
        const bool afterRemove = packages::isInstalled(name);
        std::printf("installed after remove: %s\n", afterRemove ? "yes" : "no");
        const bool ok = installed && afterInstall && removed && !afterRemove;
        std::printf("PROBE RESULT: %s\n", ok ? "ok" : "failed");
        return ok ? 0 : 2;
    }
    if (arguments.contains(QStringLiteral("--selftest"))) {
        const int index = arguments.indexOf(QStringLiteral("--selftest"));
        const QString root = index + 1 < arguments.size()
                                 ? arguments.at(index + 1)
                                 : QDir::tempPath() + QStringLiteral("/sakhr-store-check");
        return store::runSelfTest(root);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("متجر صخر: a thin window over apk."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"), QStringLiteral("Render one frame to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption sizeOption(QStringLiteral("size"), QStringLiteral("Frame size, WxH."),
                                        QStringLiteral("size"), QStringLiteral("1024x768"));
    const QCommandLineOption searchOption(QStringLiteral("search"),
                                          QStringLiteral("Search for this before the frame."),
                                          QStringLiteral("term"));
    const QCommandLineOption categoryOption(QStringLiteral("category"),
                                            QStringLiteral("Open this category first."),
                                            QStringLiteral("index"));
    const QCommandLineOption sectionOption(
        QStringLiteral("section"), QStringLiteral("Open on this section: system or search."),
        QStringLiteral("name"), QStringLiteral("system"));
    const QCommandLineOption homeOption(
        QStringLiteral("home"), QStringLiteral("Use this directory as HOME."), QStringLiteral("dir"));
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.addOption(searchOption);
    parser.addOption(categoryOption);
    parser.addOption(sectionOption);
    parser.addOption(homeOption);
    parser.process(app);

    sakhr::store::StoreWindow window;
    if (parser.value(sectionOption) == QStringLiteral("search"))
        window.showSection(sakhr::store::StoreWindow::Section::Search);
    if (parser.isSet(categoryOption))
        window.selectCategory(parser.value(categoryOption).toInt());
    else if (parser.isSet(searchOption))
        window.search(parser.value(searchOption));

    if (!parser.isSet(screenshotOption)) {
        window.show();
        return app.exec();
    }

    window.resize(sakhr::store::tokens::windowWidth, sakhr::store::tokens::windowHeight);
    window.show();
    QCoreApplication::processEvents();
    QThread::msleep(120);
    QCoreApplication::processEvents();

    const QStringList parts = parser.value(sizeOption).split(QLatin1Char('x'), Qt::SkipEmptyParts);
    const QSize size(parts.size() == 2 ? parts.at(0).toInt() : 1024,
                     parts.size() == 2 ? parts.at(1).toInt() : 768);
    QImage frame(size, QImage::Format_ARGB32_Premultiplied);
    fillDesktop(frame);
    QRect geometry(QPoint(0, 0), window.size());
    geometry.moveCenter(QPoint(size.width() / 2, size.height() / 2));
    QPainter painter(&frame);
    drawWindowShadow(painter, geometry, sakhr::ui::tokens::radiusWindow);
    painter.drawPixmap(geometry.topLeft(), grabWidget(&window));
    painter.end();
    const bool saved = frame.save(parser.value(screenshotOption));
    if (!saved)
        std::fprintf(stderr, "sakhr-store: could not write %s\n",
                     qUtf8Printable(parser.value(screenshotOption)));
    return saved ? 0 : 1;
}
