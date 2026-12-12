#include <QApplication>
#include <QLabel>
#include <QCommandLineParser>
#include <QDir>
#include <QImage>
#include <QLayout>
#include <QPainter>
#include <QPixmap>
#include <QThread>
#include <QTimer>

#include <cstdio>

#include "core/assets.h"
#include "selftest.h"
#include "taskwindow.h"
#include "tokens.h"
#include "ui/tokens.h"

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
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("مدير المهام"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    const QStringList arguments = QCoreApplication::arguments();
    if (arguments.contains(QStringLiteral("--selftest"))) {
        const int index = arguments.indexOf(QStringLiteral("--selftest"));
        const QString root = index + 1 < arguments.size()
                                 ? arguments.at(index + 1)
                                 : QDir::tempPath() + QStringLiteral("/sakhr-taskmanager-check");
        return sakhr::taskmanager::runSelfTest(root);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("مدير المهام: what is running on this machine, read from /proc."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"), QStringLiteral("Render one frame to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption sizeOption(QStringLiteral("size"), QStringLiteral("Frame size, WxH."),
                                        QStringLiteral("size"), QStringLiteral("1024x768"));
    const QCommandLineOption procOption(
        QStringLiteral("proc"), QStringLiteral("Read this directory instead of /proc."),
        QStringLiteral("dir"));
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    const QCommandLineOption stateOption(
        QStringLiteral("state"),
        QStringLiteral("Which state to render: list (default) or confirm."),
        QStringLiteral("state"), QStringLiteral("list"));
    parser.addOption(procOption);
    parser.addOption(stateOption);
    parser.process(app);

    sakhr::taskmanager::TaskWindow window;
    if (parser.isSet(procOption))
        window.setProcRoot(parser.value(procOption));

    if (!parser.isSet(screenshotOption)) {
        window.show();
        return app.exec();
    }

    window.resize(sakhr::taskmanager::tokens::windowWidth,
                  sakhr::taskmanager::tokens::windowHeight);
    window.show();
    QCoreApplication::processEvents();
    QThread::msleep(120);
    QCoreApplication::processEvents();
    // A second reading, so the frame carries real percentages instead of the
    // honest "not known yet" the first reading has to say.
    window.refresh();
    QThread::msleep(120);
    QCoreApplication::processEvents();

    if (parser.value(stateOption) == QLatin1String("dialog")) {
        QTimer::singleShot(300, [&window, &parser, &screenshotOption]() {
            QWidget *modal = QApplication::activeModalWidget();
            if (modal) {
                const bool ok = modal->grab().save(parser.value(screenshotOption));
                if (!ok)
                    std::fprintf(stderr, "sakhr-taskmanager: could not write %s\n",
                                 qUtf8Printable(parser.value(screenshotOption)));
                modal->close();
            } else {
                std::fprintf(stderr, "sakhr-taskmanager: no dialog was showing\n");
            }
        });
        window.endRow(0, true);
        return 0;
    }

    if (parser.value(stateOption) == QLatin1String("filter")) {
        window.setFilterText(QStringLiteral("sh"));
        QCoreApplication::processEvents();
    }

    if (parser.value(stateOption) == QLatin1String("sorted")) {
        window.sortByColumn(sakhr::processes::SortKey::Memory);
        QCoreApplication::processEvents();
    }

    if (parser.value(stateOption) == QLatin1String("guarded")) {
        // The first row the window refuses to end, whatever it is.
        for (int i = 0; i < window.rowCount(); ++i) {
            const QStringList parts = window.rowText(i).split(QStringLiteral(" | "));
            if (parts.value(0) == QLatin1String("Xorg")) {
                window.showGuarded(i);
                QCoreApplication::processEvents();
                break;
            }
        }
    }

    if (parser.value(stateOption) == QLatin1String("confirm")) {
        window.previewConfirm(0);
        QCoreApplication::processEvents();
    }

    const QStringList parts = parser.value(sizeOption).split(QLatin1Char('x'), Qt::SkipEmptyParts);
    const QSize size(parts.size() == 2 ? parts.at(0).toInt() : 1024,
                     parts.size() == 2 ? parts.at(1).toInt() : 768);
    // A layout that was never activated still holds the geometry it computed at
    // the default size; a live window gets a resize event and re-lays itself out,
    // the probe has to ask.
    if (QLayout *layout = window.layout())
        layout->activate();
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
        std::fprintf(stderr, "sakhr-taskmanager: could not write %s\n",
                     qUtf8Printable(parser.value(screenshotOption)));
    return saved ? 0 : 1;
}
