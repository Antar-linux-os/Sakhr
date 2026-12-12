#include "selftest.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLineEdit>
#include <QScreen>
#include <QThread>

#include <cstdio>

#include "lockwindow.h"

namespace sakhr::lock {
namespace {

int failures = 0;
int checks = 0;

void check(bool ok, const QString &what)
{
    ++checks;
    if (!ok)
        ++failures;
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", qUtf8Printable(what));
}

// The verification runs on its own thread, so a check waits for the answer
// rather than assuming it landed.
void settle(int milliseconds = 300)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < milliseconds) {
        QCoreApplication::processEvents();
        QThread::msleep(10);
    }
}

} // namespace

int runSelfTest(const QString &workDir)
{
    Q_UNUSED(workDir);
    std::printf("sakhr-lock self test\n");

    FakeAuthenticator auth(QStringLiteral("سليم"));
    LockWindow window(&auth);
    window.setUser(QStringLiteral("مستخدم"));
    // The way it is started in the session: full screen, not a window someone can
    // resize into the corner.
    window.showFullScreen();
    settle();
    const QSize screenSize = QGuiApplication::primaryScreen()->size();

    check(window.promptText() == QStringLiteral("اكتب كلمة السر"),
          QStringLiteral("the screen asks for the password in Arabic and names nobody: %1")
              .arg(window.promptText()));
    // The field's own pixels: one character typed, and where it lands.
    if (QLineEdit *field = window.findChild<QLineEdit *>(QStringLiteral("passwordField"))) {
        field->setText(QStringLiteral("x"));
        QApplication::processEvents();
        const QImage image = field->grab().toImage();
        int firstDark = -1;
        for (int x = 0; x < image.width() && firstDark < 0; ++x)
            for (int y = 0; y < image.height(); ++y)
                if (image.pixelColor(x, y).lightness() > 150) {
                    firstDark = x;
                    break;
                }
        check(firstDark > field->width() / 2,
              QStringLiteral("and the caret and the bullets start at the right: %1 of %2")
                  .arg(firstDark).arg(field->width()));
        field->clear();
        QApplication::processEvents();
    } else {
        check(false, QStringLiteral("there is a password field"));
    }
    check(window.isVisible(), QStringLiteral("and it is up"));
    check(window.size() == screenSize,
          QStringLiteral("covering the whole screen: %1x%2 of %3x%4")
              .arg(window.width()).arg(window.height())
              .arg(screenSize.width()).arg(screenSize.height()));

    // Esc is not a way out.
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    QApplication::sendEvent(&window, &escape);
    settle(120);
    check(window.isVisible() && !window.unlocked(),
          QStringLiteral("Esc does not let anyone past it"));

    // A wrong password: refused, counted, and the field emptied before the answer.
    window.tryPassword(QStringLiteral("غلط"));
    check(window.typedText().isEmpty(),
          QStringLiteral("the field is empty the moment the password is handed over"));
    settle();
    check(window.isVisible() && !window.unlocked(),
          QStringLiteral("a wrong password leaves the screen where it is"));
    check(window.failedTries() == 1, QStringLiteral("and counts the try: %1").arg(window.failedTries()));
    check(window.statusText().contains(QStringLiteral("غلط")),
          QStringLiteral("saying so in words: %1").arg(window.statusText()));
    check(window.triesText().contains(QStringLiteral("محاولة")),
          QStringLiteral("and how many have failed, with no threat attached: %1")
              .arg(window.triesText()));
    check(auth.asked() == 1, QStringLiteral("the password reached the verifier once: %1").arg(auth.asked()));

    // The right password: the only way out.
    window.tryPassword(QStringLiteral("سليم"));
    settle();
    check(window.unlocked(), QStringLiteral("the right password unlocks it"));
    check(!window.isVisible(), QStringLiteral("and the screen goes away"));

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::lock
