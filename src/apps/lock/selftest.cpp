#include "selftest.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QRect>
#include <QScreen>
#include <QThread>

#include <algorithm>
#include <cmath>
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

// WCAG relative luminance, so that "legible" is a number and not an opinion.
double luminance(const QColor &colour)
{
    const auto channel = [](double c) {
        return c <= 0.03928 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(colour.redF()) + 0.7152 * channel(colour.greenF())
           + 0.0722 * channel(colour.blueF());
}

double contrast(const QColor &a, const QColor &b)
{
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

// What a person actually sees: the brightest ink inside a line, read off the
// rendered screen, against the surface right beside it. A colour constant can be
// right while the screen is wrong, so the check reads pixels.
double inkContrast(QWidget *window, const QString &objectName)
{
    const QImage image = window->grab().toImage();
    const QColor background = image.pixelColor(2, 2);
    const QLabel *label = window->findChild<QLabel *>(objectName);
    if (!label)
        return 0.0;
    const QRect area = label->geometry().intersected(image.rect());
    QColor brightest = background;
    double best = -1.0;
    for (int y = area.top(); y <= area.bottom(); ++y)
        for (int x = area.left(); x <= area.right(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            const double light = luminance(pixel);
            if (light > best) {
                best = light;
                brightest = pixel;
            }
        }
    return contrast(brightest, background);
}

// The edge of a control, read off the screen: the brightest of the first pixels of
// its left side against the surface around it, away from the rounded corners. It
// carries both references, because a border sits between two surfaces and a ratio
// that does not name the one it was measured against is a number nobody can check.
struct EdgeMeasure
{
    double againstPage = 0.0;
    double againstField = 0.0;
};

EdgeMeasure edgeContrast(QWidget *window, const QString &objectName)
{
    const QImage image = window->grab().toImage();
    const QColor page = image.pixelColor(2, 2);
    const QLineEdit *field = window->findChild<QLineEdit *>(objectName);
    if (!field)
        return EdgeMeasure{};
    const QRect area = field->geometry().intersected(image.rect());
    const int y = area.center().y();
    QColor border = page;
    double best = -1.0;
    for (int x = area.left(); x <= area.left() + 2 && x <= area.right(); ++x) {
        const QColor pixel = image.pixelColor(x, y);
        const double light = luminance(pixel);
        if (light > best) {
            best = light;
            border = pixel;
        }
    }
    // A little way in from the edge, so the border is measured against both the
    // page it sits on and the field it encloses.
    const QColor interior = image.pixelColor(area.left() + 8, y);
    return EdgeMeasure{contrast(border, page), contrast(border, interior)};
}

} // namespace

int runSelfTest(const QString &workDir)
{
    // Which of these have been watched to fail, and which are still trusted.
    //
    // Watched to fail, each by putting the old value back: the refusal's contrast
    // (the muted red at 7.2:1 failed three checks), its hierarchy over the count,
    // the field's edge (the 1px border at 1.59:1), and the caret's end (the
    // AlignRight bug that mirrored it to the left, found before it was fixed).
    //
    // NOT watched to fail: Esc, the whole-screen cover, the field emptied before
    // the answer, the password reaching the verifier exactly once, and the right
    // password being the only thing that closes the screen. Those are checks we
    // trust, which is a different sentence from checks that work. Each gets its
    // turn when there is an image that can break it on purpose. Do not read
    // "18 checks, 0 failures" as eighteen proven checks.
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

    // The field's boundary, measured the same way the words were: a control whose
    // edge cannot be seen is a control a person has to guess at.
    const EdgeMeasure edge = edgeContrast(&window, QStringLiteral("passwordField"));
    check(edge.againstPage >= 3.0 && edge.againstField >= 3.0,
          QStringLiteral("and the field's own edge can be seen: %1:1 against the field, "
                         "%2:1 against the page")
              .arg(edge.againstField, 0, 'f', 2).arg(edge.againstPage, 0, 'f', 2));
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

    // The refusal is the only feedback a wrong try gives, so it has to be the
    // most legible thing on the screen after the title: brighter than the body
    // text around it, and the count of tries a lower voice of the same message.
    const double refusal = inkContrast(&window, QStringLiteral("statusLine"));
    const double count = inkContrast(&window, QStringLiteral("triesLine"));
    const double body = inkContrast(&window, QStringLiteral("promptLine"));
    check(refusal >= 8.0,
          QStringLiteral("the refusal is bright enough to read on a bad monitor: %1:1")
              .arg(refusal, 0, 'f', 2));
    check(refusal > body,
          QStringLiteral("and brighter than the body text around it: %1:1 against %2:1")
              .arg(refusal, 0, 'f', 2).arg(body, 0, 'f', 2));
    check(count >= 6.0,
          QStringLiteral("the count of failed tries stays readable at a lower weight: %1:1")
              .arg(count, 0, 'f', 2));
    check(refusal > count,
          QStringLiteral("under the refusal, not over it: %1:1 against %2:1")
              .arg(refusal, 0, 'f', 2).arg(count, 0, 'f', 2));

    // The right password: the only way out.
    window.tryPassword(QStringLiteral("سليم"));
    settle();
    check(window.unlocked(), QStringLiteral("the right password unlocks it"));
    check(!window.isVisible(), QStringLiteral("and the screen goes away"));

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::lock
