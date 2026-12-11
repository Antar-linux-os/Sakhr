#include "selftest.h"

#include <QCoreApplication>
#include <QDir>
#include <QFocusEvent>
#include <QLabel>
#include <QLayout>
#include <QSettings>
#include <QStackedWidget>
#include <QThread>

#include "core/settingsstore.h"
#include "pages.h"
#include "settingswindow.h"
#include "tokens.h"
#include "ui/tokens.h"
#include "widgets.h"

namespace sakhr::settings {
namespace {

int failures = 0;
int checks = 0;

void check(bool ok, const QString &what)
{
    ++checks;
    if (!ok)
        ++failures;
    qInfo("%s  %s", ok ? "ok  " : "FAIL", qUtf8Printable(what));
}

void settle()
{
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QThread::msleep(20);
    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
}

// Every label under a page, joined: the checks look for the words the concept
// puts on a page, not for a widget's private text.
QString allText(QWidget *page)
{
    QStringList parts;
    if (!page)
        return QString();
    const auto labels = page->findChildren<QLabel *>();
    for (const QLabel *label : labels)
        parts.append(label->text());
    return parts.join(QStringLiteral(" | "));
}

QSettings conf()
{
    return QSettings(SettingsStore::configFilePath(), QSettings::IniFormat);
}

} // namespace

int runSelfTest(const QString &root)
{
    failures = 0;
    checks = 0;

    QDir(root).removeRecursively();
    QDir().mkpath(root + QStringLiteral("/home/.config"));
    qInfo("sakhr-settings-app self-test in %s", qUtf8Printable(root));
    qInfo("settings file: %s", qUtf8Printable(SettingsStore::configFilePath()));

    SettingsWindow window;
    // Shown (on the offscreen platform), because focus, and therefore the focus
    // ring, only exists for a window that is up.
    window.show();
    settle();

    // ---- the frame the concept draws ---------------------------------------
    qInfo("shown size %dx%d", window.width(), window.height());
    check(window.size() == QSize(tokens::windowWidth, tokens::windowHeight),
          QStringLiteral("window is the concept's %1x%2")
              .arg(tokens::windowWidth)
              .arg(tokens::windowHeight));
    check(window.layoutDirection() == Qt::RightToLeft, QStringLiteral("the window is RTL"));

    if (QWidget *p = window.pageAt(1)) {
        QLayout *l = p->layout();
        for (int i = 0; i < l->count(); ++i) {
            QLayoutItem *it = l->itemAt(i);
            QString name = QStringLiteral("item");
            if (it->widget())
                name = QString::fromLatin1(it->widget()->metaObject()->className());
            else if (it->layout())
                name = QStringLiteral("layout");
            else if (it->spacerItem())
                name = QStringLiteral("spacer");
            qInfo("  item %d %s hint h=%d min h=%d", i, qUtf8Printable(name),
                  it->sizeHint().height(), it->minimumSize().height());
        }
    }

    // ---- every page fits the concept's window -----------------------------
    // A page taller than the window is squeezed, and the labels come out as
    // slivers; this is the check that keeps that from coming back.
    {
        bool fits = true;
        QStringList tooTall;
        for (int i = 0; i < window.categoryCount(); ++i) {
            QWidget *page = window.pageAt(i);
            if (!page)
                continue;
            const int needed = page->layout() ? page->layout()->minimumSize().height() : 0;
            // Every page gets the same room when it is shown, whether or not it
            // is the one on screen right now.
            const int room = window.height() - sakhr::ui::tokens::titlebarHeight
                             - 2 * sakhr::ui::tokens::windowBorder;
            if (needed > room) {
                fits = false;
                tooTall.append(QStringLiteral("%1 needs %2 of %3")
                                   .arg(window.categoryLabel(i))
                                   .arg(needed)
                                   .arg(room));
            }
        }
        check(fits, QStringLiteral("every page fits the window's pane (%1)")
                        .arg(tooTall.isEmpty() ? QStringLiteral("all fit")
                                               : tooTall.join(QStringLiteral(", "))));
    }

    // ---- the categories, in the concept's order ----------------------------
    const QStringList expected{QStringLiteral("عام"), QStringLiteral("المظهر"),
                               QStringLiteral("الشاشة"), QStringLiteral("الشبكة"),
                               QStringLiteral("الحساب"), QStringLiteral("عن صخر")};
    QStringList actual;
    for (int i = 0; i < window.categoryCount(); ++i)
        actual.append(window.categoryLabel(i));
    check(actual == expected,
          QStringLiteral("categories are عام، المظهر، الشاشة، الشبكة، الحساب (then عن صخر): %1")
              .arg(actual.join(QStringLiteral("، "))));

    // ---- المظهر is what the concept draws ----------------------------------
    window.showCategory(1);
    settle();
    check(window.windowTitleText() == QStringLiteral("الإعدادات — المظهر"),
          QStringLiteral("the title bar reads «الإعدادات — المظهر» (it reads: %1)")
              .arg(window.windowTitleText()));
    const QString appearanceText = allText(window.pageAt(1));
    check(appearanceText.contains(QStringLiteral("المظهر والأداء")),
          QStringLiteral("المظهر page is headed «المظهر والأداء»"));
    check(appearanceText.contains(QStringLiteral("الأنيميشن"))
              && appearanceText.contains(QStringLiteral("الشفافية")),
          QStringLiteral("المظهر page has الأنيميشن and الشفافية"));
    check(appearanceText.contains(QStringLiteral("للأجهزة الضعيفة")),
          QStringLiteral("المظهر page carries the note line"));

    // ---- the animation switch writes the shell's store and the file --------
    SettingsStore &store = *window.store();
    AppearancePage *appearance = window.appearancePage();
    store.setWeakMode(false);
    store.setEffectsEnabled(true);
    store.setTransparencyPercent(35);
    settle();
    check(appearance->animationSwitch()->isOn(), QStringLiteral("switch shows the store: on"));
    check(appearance->animationState() == QStringLiteral("مفعّل"),
          QStringLiteral("the state word reads «مفعّل»"));

    appearance->animationSwitch()->setOn(false);
    settle();
    check(!store.effectsEnabled(), QStringLiteral("switching it off turns effects off"));
    check(appearance->animationState() == QStringLiteral("متوقف"),
          QStringLiteral("the state word reads «متوقف»"));
    {
        QSettings file = conf();
        check(!file.value(QStringLiteral("appearance/effects"), true).toBool(),
              QStringLiteral("appearance/effects is false in settings.conf"));
    }

    // ---- the transparency slider ------------------------------------------
    appearance->transparencySlider()->setValue(60);
    settle();
    check(store.transparencyPercent() == 60,
          QStringLiteral("slider at 60 writes 60 (store says %1)").arg(store.transparencyPercent()));
    {
        QSettings file = conf();
        check(file.value(QStringLiteral("appearance/transparency"), -1).toInt() == 60,
              QStringLiteral("appearance/transparency is 60 in settings.conf"));
    }

    // ---- weak mode overrules both -----------------------------------------
    store.setEffectsEnabled(true);
    store.setWeakMode(true);
    settle();
    check(!store.effectsEnabled(), QStringLiteral("weak mode turns effects off"));
    check(store.transparencyPercent() == 0, QStringLiteral("weak mode takes transparency to 0"));
    check(!appearance->animationSwitch()->isOn(),
          QStringLiteral("the switch follows weak mode back to off"));

    // ---- عام: the language rows write the store ---------------------------
    GeneralPage *general = window.generalPage();
    window.showCategory(0);
    settle();
    check(window.windowTitleText() == QStringLiteral("الإعدادات — عام"),
          QStringLiteral("the title bar reads «الإعدادات — عام» (it reads: %1)")
              .arg(window.windowTitleText()));
    const bool digitsBefore = store.arabicDigits();
    general->digitsSwitch()->setOn(!digitsBefore);
    settle();
    check(store.arabicDigits() == !digitsBefore,
          QStringLiteral("the digits switch writes arabic_digits"));
    {
        QSettings file = conf();
        check(file.value(QStringLiteral("language/arabic_digits"), !digitsBefore).toBool()
                  == !digitsBefore,
              QStringLiteral("language/arabic_digits is in settings.conf"));
    }
    const bool hijriBefore = store.hijriCalendar();
    general->calendarSwitch()->setOn(!hijriBefore);
    settle();
    check(store.hijriCalendar() == !hijriBefore,
          QStringLiteral("the calendar switch writes hijri_calendar"));

    // ---- the switch rings for the keyboard, never for a click -------------
    // The focus reason is delivered directly: a headless run has no window
    // manager to hand out activation, and the rule being checked is the
    // widget's, not the window manager's.
    {
        QFocusEvent keyboard(QEvent::FocusIn, Qt::TabFocusReason);
        QCoreApplication::sendEvent(general->digitsSwitch(), &keyboard);
        check(general->digitsSwitch()->drawsFocusRing(),
              QStringLiteral("a tabbed-to switch shows a focus ring"));
        QFocusEvent mouse(QEvent::FocusIn, Qt::MouseFocusReason);
        QCoreApplication::sendEvent(general->digitsSwitch(), &mouse);
        check(!general->digitsSwitch()->drawsFocusRing(),
              QStringLiteral("a clicked switch draws no ring"));
        QFocusEvent away(QEvent::FocusOut, Qt::ActiveWindowFocusReason);
        QCoreApplication::sendEvent(general->digitsSwitch(), &away);
        check(!general->digitsSwitch()->drawsFocusRing(),
              QStringLiteral("the ring goes when the focus leaves"));
    }

    // ---- the stub pages say what they will hold ---------------------------
    const QString screen = allText(window.pageAt(2));
    const QString network = allText(window.pageAt(3));
    const QString account = allText(window.pageAt(4));
    check(screen.contains(QStringLiteral("السطوع")),
          QStringLiteral("الشاشة says it will hold brightness"));
    check(network.contains(QStringLiteral("الواي فاي")),
          QStringLiteral("الشبكة says it will hold wi-fi"));
    check(account.contains(QStringLiteral("كلمة السر")),
          QStringLiteral("الحساب says it will hold the password"));
    check(screen.contains(QStringLiteral("لسه")) || network.contains(QStringLiteral("لسه")),
          QStringLiteral("a stub says it is not built yet"));

    // ---- عن صخر names the two versions ------------------------------------
    window.showCategory(5);
    settle();
    AboutPage *about = window.aboutPage();
    check(about->value(QStringLiteral("Qt")) == QString::fromLatin1(qVersion()),
          QStringLiteral("About names Qt %1").arg(QString::fromLatin1(qVersion())));
    const QString libfm = about->value(QStringLiteral("libfm-qt"));
    check(!libfm.isEmpty(),
          QStringLiteral("About names libfm-qt: %1").arg(libfm));
    check(about->value(QStringLiteral("الإصدار")) == QStringLiteral("0.1.0"),
          QStringLiteral("About names the shell's version"));
    check(window.windowTitleText() == QStringLiteral("الإعدادات — عن صخر"),
          QStringLiteral("the title bar reads «الإعدادات — عن صخر» (it reads: %1)")
              .arg(window.windowTitleText()));

    // ---- every row opens a page -------------------------------------------
    bool allPages = true;
    for (int i = 0; i < window.categoryCount(); ++i) {
        window.showCategory(i);
        settle();
        if (!window.pageAt(i) || window.pageTitle().isEmpty())
            allPages = false;
    }
    check(allPages, QStringLiteral("every category opens its page"));

    qInfo("%d checks, %d failures", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::settings
