#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QScreen>
#include <QThread>

#include <cstdio>
#include <memory>

#include "lockwindow.h"
#include "pam.h"
#include "selftest.h"

namespace {

QPixmap grabWidget(QWidget *widget)
{
    return widget->grab();
}

void fillDesktop(QImage &frame)
{
    // The frame is what a person would see: the locked screen over the desktop,
    // and the desktop is not visible at all.
    frame.fill(QColor(0x10, 0x11, 0x13));
}

} // namespace

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-lock"));

    const QStringList arguments = QApplication::arguments();
    if (arguments.contains(QStringLiteral("--selftest"))) {
        const int index = arguments.indexOf(QStringLiteral("--selftest"));
        const QString workDir = index + 1 < arguments.size() ? arguments.at(index + 1) : QString();
        return sakhr::lock::runSelfTest(workDir);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("الشاشة المقفولة: the system checks the password, not us."));
    parser.addHelpOption();
    const QCommandLineOption screenshotOption(
        QStringLiteral("screenshot"), QStringLiteral("Render one frame to this PNG and exit."),
        QStringLiteral("path"));
    const QCommandLineOption sizeOption(QStringLiteral("size"), QStringLiteral("Frame size, WxH."),
                                        QStringLiteral("size"), QStringLiteral("1024x768"));
    const QCommandLineOption userOption(QStringLiteral("user"), QStringLiteral("Whose session."),
                                        QStringLiteral("name"));
    const QCommandLineOption stateOption(
        QStringLiteral("state"),
        QStringLiteral("Which state to render: locked (default) or wrong."),
        QStringLiteral("state"), QStringLiteral("locked"));
    parser.addOption(stateOption);
    const QCommandLineOption fakeOption(
        QStringLiteral("fake-password"),
        QStringLiteral("Use a stand-in verifier that accepts this word. For frames and checks "
                       "only; a real lock always asks the system."),
        QStringLiteral("word"));
    parser.addOption(screenshotOption);
    parser.addOption(sizeOption);
    parser.addOption(userOption);
    parser.addOption(fakeOption);
    parser.process(app);

    std::unique_ptr<sakhr::lock::FakeAuthenticator> fake;
    std::unique_ptr<sakhr::lock::Authenticator> system;
    sakhr::lock::Authenticator *auth = nullptr;
    if (parser.isSet(fakeOption)) {
        fake = std::make_unique<sakhr::lock::FakeAuthenticator>(parser.value(fakeOption));
        auth = fake.get();
    } else {
        system = sakhr::lock::makePamAuthenticator(QStringLiteral("sakhr-lock"));
        auth = system.get();
    }

    // No verifier means no lock: a screen nobody can get past is worse than an
    // honest refusal, and the shell says so.
    if (!auth || !auth->available()) {
        std::fprintf(stderr, "sakhr-lock: no system verifier on this machine\n");
        return 2;
    }

    sakhr::lock::LockWindow window(auth);
    window.setUser(parser.isSet(userOption) ? parser.value(userOption) : QString());

    if (!parser.isSet(screenshotOption)) {
        window.showFullScreen();
        return app.exec();
    }

    const QStringList parts = parser.value(sizeOption).split(QLatin1Char('x'), Qt::SkipEmptyParts);
    const QSize size(parts.size() == 2 ? parts.at(0).toInt() : 1024,
                     parts.size() == 2 ? parts.at(1).toInt() : 768);
    // A fullscreen window ignores a resize; the frame is a window of the size
    // asked for, drawn over the desktop it would be covering.
    window.setWindowState(Qt::WindowNoState);
    window.resize(size);
    window.show();
    QCoreApplication::processEvents();
    QThread::msleep(60);
    QCoreApplication::processEvents();

    if (parser.value(stateOption) == QLatin1String("wrong")) {
        // One wrong password, and the time it takes the verifier to say no.
        window.tryPassword(QStringLiteral("غلط"));
        QElapsedTimer wait;
        wait.start();
        while (wait.elapsed() < 400) {
            QCoreApplication::processEvents();
            QThread::msleep(10);
        }
    }

    QImage frame(size, QImage::Format_ARGB32_Premultiplied);
    fillDesktop(frame);
    QPainter painter(&frame);
    painter.drawPixmap(0, 0, grabWidget(&window));
    painter.end();
    const bool saved = frame.save(parser.value(screenshotOption));
    if (!saved)
        std::fprintf(stderr, "sakhr-lock: could not write %s\n",
                     qUtf8Printable(parser.value(screenshotOption)));
    return saved ? 0 : 1;
}
