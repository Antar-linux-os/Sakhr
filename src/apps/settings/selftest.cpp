#include "selftest.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFocusEvent>
#include <QLineEdit>
#include <QLabel>
#include <QLayout>
#include <QSettings>
#include <QStackedWidget>
#include <QThread>

#include "core/settingsstore.h"
#include "core/theme.h"
#include "core/display.h"
#include "pages.h"
#include "settingswindow.h"

#include "core/shortcuts.h"
#include "tokens.h"
#include "ui/ink.h"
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
    // A settings row's label sits at the physical right of its column. Qt
    // mirrors AlignRight to the visual left in a right-to-left layout, so this
    // renders the app's own label and looks at the pixels rather than at the
    // flags, which say AlignRight either way.
    {
        QLabel *label = makeRowLabel(QStringLiteral("صخر"));
        label->setLayoutDirection(Qt::RightToLeft);
        label->resize(240, 24);
        const QRect ink = sakhr::ui::inkBounds(label);
        check(ink.width() > 0 && ink.left() > 120 && ink.right() >= 232,
              QStringLiteral("a row's label hugs the physical right (%1,%2)")
                  .arg(ink.left()).arg(ink.right()));
        delete label;
    }

    failures = 0;
    checks = 0;

    QDir(root).removeRecursively();
    QDir().mkpath(root + QStringLiteral("/home/.config"));
    qInfo("sakhr-settings-app self-test in %s", qUtf8Printable(root));
    qInfo("settings file: %s", qUtf8Printable(SettingsStore::configFilePath()));

    const QString root_ = root;
    const QString blRoot = root_ + QStringLiteral("/backlight");
    QDir().mkpath(blRoot + QStringLiteral("/intel_backlight"));
    auto write = [](const QString &path, const QByteArray &value) {
        QFile file(path);
        file.open(QIODevice::WriteOnly | QIODevice::Text);
        file.write(value);
        file.close();
    };
    write(blRoot + QStringLiteral("/intel_backlight/max_brightness"), "1000");
    write(blRoot + QStringLiteral("/intel_backlight/brightness"), "400");
    qputenv("SAKHR_BACKLIGHT_ROOT", blRoot.toUtf8());
    qInfo("backlight root %s, devices %d", qUtf8Printable(sakhr::display::backlightRoot()),
          int(sakhr::display::backlights().size()));

    const sakhr::display::Backlight found = sakhr::display::backlight();
    check(found.name == QStringLiteral("intel_backlight"),
          QStringLiteral("the backlight device is found (%1)").arg(found.name));
    check(found.percent() == 40,
          QStringLiteral("40 of 1000 reads as %1%").arg(found.percent()));
    {
        QFile probe(sakhr::display::backlightRoot() + QLatin1Char('/') + found.name
                    + QStringLiteral("/brightness"));
        qInfo("probe open: %d %s", int(probe.open(QIODevice::WriteOnly | QIODevice::Text)),
              qUtf8Printable(probe.errorString()));
        probe.close();
    }
    check(sakhr::display::setPercent(found, 70), QStringLiteral("writing 70% succeeds"));
    {
        QFile file(blRoot + QStringLiteral("/intel_backlight/brightness"));
        file.open(QIODevice::ReadOnly | QIODevice::Text);
        const int raw = QString::fromUtf8(file.readAll()).trimmed().toInt();
        check(raw == 700, QStringLiteral("70% wrote %1 of 1000").arg(raw));
    }
    check(sakhr::display::setPercent(found, 0), QStringLiteral("zero is accepted"));
    {
        QFile file(blRoot + QStringLiteral("/intel_backlight/brightness"));
        file.open(QIODevice::ReadOnly | QIODevice::Text);
        const int raw = QString::fromUtf8(file.readAll()).trimmed().toInt();
        check(raw >= 1, QStringLiteral("zero is clamped to %1, never a black screen").arg(raw));
    }


    // A stand-in wlr-randr, so the resolution path runs here as it would on a
    // wlroots session: it answers --json with two modes, accepts one of them,
    // refuses another with a message, and records every call it gets.
    {
        const QString binDir = root_ + QStringLiteral("/bin");
        QDir().mkpath(binDir);
        const QString tool = binDir + QStringLiteral("/wlr-randr");
        QFile script(tool);
        script.open(QIODevice::WriteOnly | QIODevice::Text);
        script.write(R"SH(#!/bin/sh
log="$(dirname "$0")/calls.log"
echo "$@" >> "$log"
case "$1" in
  --json)
    printf '%s' '[{"name":"eDP-1","enabled":true,"modes":['
    printf '%s' '{"width":1920,"height":1080,"refresh":60.0,"current":true,"preferred":true},'
    printf '%s' '{"width":1280,"height":720,"refresh":60.0,"current":false,"preferred":false},'
    printf '%s' '{"width":1024,"height":768,"refresh":60.0,"current":false,"preferred":false}]}]'
    ;;
  *)
    case "$4" in
      *1280x720*) echo "cannot apply mode" >&2; exit 1 ;;
      *) exit 0 ;;
    esac
    ;;
esac
)SH");
        script.close();
        QFile::setPermissions(tool, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                        | QFile::ReadGroup | QFile::ExeGroup
                                        | QFile::ReadOther | QFile::ExeOther);
        // A stand-in nmcli, so the Wi-Fi half runs here as it would under
        // NetworkManager: it answers the list, accepts one network, refuses
        // another in nmcli's own words, and records argv and stdin separately so
        // the check can prove the passphrase never lands in argv.
        const QString nmcli = binDir + QStringLiteral("/nmcli");
        QFile nm(nmcli);
        nm.open(QIODevice::WriteOnly | QIODevice::Text);
        nm.write(R"SH(#!/bin/sh
dir="$(dirname "$0")"
echo "ARGS $*" >> "$dir/calls.log"
case "$*" in
  *"wifi list"*)
    cat <<'LIST'
*:Cafe\:Guest:74:WPA2
:Neighbour:41:WPA2
:Coffee:33:
LIST
    ;;
  *connect*)
    line=""
    IFS= read -r line || true
    echo "$line" >> "$dir/stdin.log"
    case "$*" in
      *Coffee*) echo "Error: No network with SSID 'Coffee' found." >&2; exit 4 ;;
      *) echo "Device 'wlan0' successfully activated with 'wpa-psk'."; exit 0 ;;
    esac
    ;;
esac
exit 0
)SH");
        nm.close();
        QFile::setPermissions(nmcli, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                         | QFile::ReadGroup | QFile::ExeGroup
                                         | QFile::ReadOther | QFile::ExeOther);

        qputenv("PATH", binDir.toUtf8() + ':' + qgetenv("PATH"));
        qputenv("WAYLAND_DISPLAY", "wayland-sakhr-test");

        // A made-up /sys/class/net: one cable that is plugged in, one wireless
        // interface, and the loopback the page must leave out.
        const QString netRoot = root_ + QStringLiteral("/net");
        QDir().mkpath(netRoot + QStringLiteral("/lo"));
        write(netRoot + QStringLiteral("/lo/operstate"), "unknown");
        QDir().mkpath(netRoot + QStringLiteral("/enp1s0"));
        write(netRoot + QStringLiteral("/enp1s0/operstate"), "up");
        write(netRoot + QStringLiteral("/enp1s0/carrier"), "1");
        QDir().mkpath(netRoot + QStringLiteral("/wlan0/wireless"));
        write(netRoot + QStringLiteral("/wlan0/operstate"), "up");
        write(netRoot + QStringLiteral("/wlan0/carrier"), "1");
        qputenv("SAKHR_NET_ROOT", netRoot.toUtf8());

        // A made-up rfkill: a wi-fi radio and a bluetooth one, both on, and a
        // device file the writes land in so the bytes can be checked.
        const QString rfRoot = root_ + QStringLiteral("/rfkill");
        QDir().mkpath(rfRoot + QStringLiteral("/rfkill0"));
        write(rfRoot + QStringLiteral("/rfkill0/type"), "wlan");
        write(rfRoot + QStringLiteral("/rfkill0/soft"), "0");
        write(rfRoot + QStringLiteral("/rfkill0/hard"), "0");
        QDir().mkpath(rfRoot + QStringLiteral("/rfkill1"));
        write(rfRoot + QStringLiteral("/rfkill1/type"), "bluetooth");
        write(rfRoot + QStringLiteral("/rfkill1/soft"), "0");
        write(rfRoot + QStringLiteral("/rfkill1/hard"), "0");
        // A made-up applications directory: two visible entries and one that
        // asks not to be shown, which the list must leave out.
        const QString appsRoot = root_ + QStringLiteral("/applications");
        QDir().mkpath(appsRoot);
        write(appsRoot + QStringLiteral("/firefox.desktop"),
              "[Desktop Entry]\nType=Application\nName=Firefox\nExec=firefox %u\n");
        write(appsRoot + QStringLiteral("/files.desktop"),
              "[Desktop Entry]\nType=Application\nName=الملفات\nExec=sakhr-filemanager %f\n");
        write(appsRoot + QStringLiteral("/hidden.desktop"),
              "[Desktop Entry]\nType=Application\nName=مخفي\nExec=hidden-thing\nNoDisplay=true\n");
        qputenv("SAKHR_APPLICATIONS_DIRS", appsRoot.toUtf8());

        qputenv("SAKHR_RFKILL_ROOT", rfRoot.toUtf8());
        const QString rfDevice = root_ + QStringLiteral("/rfkill-device");
        write(rfDevice, "");
        qputenv("SAKHR_RFKILL_DEVICE", rfDevice.toUtf8());
    }

    SettingsWindow window;
    // Shown (on the offscreen platform), because focus, and therefore the focus
    // ring, only exists for a window that is up.
    window.show();
    settle();

    // ---- the frame the concept draws ---------------------------------------
    qInfo("shown size %dx%d", window.width(), window.height());
    for (int i = 0; i < window.categoryCount(); ++i)
        if (QWidget *pg = window.pageAt(i))
            qInfo("  page %d min width %d", i, pg->minimumSizeHint().width());
    if (QWidget *pg = window.pageAt(2))
        for (QObject *child : pg->children())
            if (auto *w = qobject_cast<QWidget *>(child))
                if (w->minimumSizeHint().width() > 300)
                    qInfo("    wide child %s min %d text %s", w->metaObject()->className(),
                          w->minimumSizeHint().width(),
                          qUtf8Printable(qobject_cast<QLabel *>(w)
                                             ? qobject_cast<QLabel *>(w)->text()
                                             : QString()));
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
                               QStringLiteral("الشاشة"), QStringLiteral("الشريط"),
                               QStringLiteral("الشبكة"), QStringLiteral("الحساب"),
                               QStringLiteral("عن صخر"), QStringLiteral("الاختصارات")};
    QStringList actual;
    for (int i = 0; i < window.categoryCount(); ++i)
        actual.append(window.categoryLabel(i));
    check(actual == expected,
          QStringLiteral("categories are عام، المظهر، الشاشة، الشريط، الشبكة، الحساب، then عن صخر "
                         "and الاختصارات: %1")
              .arg(actual.join(QStringLiteral("، "))));

    // ---- الاختصارات is the shell's own table, read, not copied --------------
    if (ShortcutsPage *page = window.shortcutsPage()) {
        const QString shortcutsText = allText(window.pageAt(7));
        const QVector<sakhr::Shortcut> owned = sakhr::Shortcuts::owned();
        check(page->listedIds().size() == owned.size(),
              QStringLiteral("every shortcut the shell binds is listed: %1 of %2")
                  .arg(page->listedIds().size()).arg(owned.size()));
        check(shortcutsText.contains(QStringLiteral("Win+E"))
                  && shortcutsText.contains(QStringLiteral("تفتح الملفات")),
              QStringLiteral("with its keys and what it does in Arabic: %1")
                  .arg(shortcutsText.left(120)));
        check(shortcutsText.contains(QStringLiteral("لسه مش متبني")),
              QStringLiteral("and the ones whose application is not built say so"));
        check(!page->listedIds().contains(QStringLiteral("alt-tab"))
                  && !page->listedIds().contains(QStringLiteral("app-clipboard")),
              QStringLiteral("nothing the shell does not bind is listed"));
    } else {
        check(false, QStringLiteral("there is a shortcuts page"));
    }

    // ---- المظهر is what the concept draws ----------------------------------
    window.showCategory(1);
    settle();
    check(window.windowTitleText() == QStringLiteral("الإعدادات — المظهر"),
          QStringLiteral("the title bar reads «الإعدادات — المظهر» (it reads: %1)")
              .arg(window.windowTitleText()));
    const QString appearanceText = allText(window.pageAt(1));
    check(appearanceText.contains(QStringLiteral("المظهر والأداء")),
          QStringLiteral("المظهر page is headed «المظهر والأداء»"));
    check(appearanceText.contains(QStringLiteral("التأثيرات"))
              && appearanceText.contains(QStringLiteral("الشفافية")),
          QStringLiteral("المظهر page has التأثيرات and الشفافية"));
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

    // ---- and the other side reads it: the panel paints with this ----------
    // The panel does not read the percentage for itself; it asks core for the
    // colour it should paint (panel.cpp: theme::withTransparency(panelBg,
    // transparencyPercent)). That is the reader this check crosses to, so a
    // slider that writes 60 has to come out as a see-through panel colour.
    {
        const QColor solid = sakhr::theme::panelBg();
        const QColor painted = sakhr::theme::withTransparency(solid, store.transparencyPercent());
        check(painted.alpha() < 255,
              QStringLiteral("the panel's own paint colour is see-through at 60 (%1)")
                  .arg(painted.alpha()));
        check(sakhr::theme::withTransparency(solid, 0).alpha() == 255,
              QStringLiteral("and opaque at 0"));
    }

    // ---- a second reader sees the same values ------------------------------
    // The panel and the start menu build their own SettingsStore at startup, so
    // what the window wrote has to be readable by a store that was not the one
    // that wrote it.
    {
        SettingsStore reader;
        check(!reader.effectsEnabled(),
              QStringLiteral("a fresh reader sees effects off, as the switch left it"));
        check(reader.transparencyPercent() == 60,
              QStringLiteral("and transparency 60 (reader says %1)")
                  .arg(reader.transparencyPercent()));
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

    // ---- الشاشة: the kernel's backlight, against a made-up device ---------
    {
        ScreenPage *screen = window.screenPage();
        check(screen && screen->hasBacklight(),
              QStringLiteral("الشاشة page found the device (%1)")
                  .arg(screen ? screen->deviceName() : QString()));
        check(screen && (screen->hasOutputs() ? screen->modeCount() > 0
                                             : !screen->modeSummary().isEmpty()),
              QStringLiteral("الشاشة page shows the mode (%1)")
                  .arg(screen && screen->hasOutputs()
                           ? QStringLiteral("%1 modes on %2").arg(screen->modeCount())
                                 .arg(screen->outputName())
                           : (screen ? screen->modeSummary() : QString())));
        // 3, not 2: الألوان sits between المظهر and الشاشة.
        window.showCategory(3);
        settle();
        if (screen) {
            screen->setBrightnessPercent(55);
            settle();
            QFile file(blRoot + QStringLiteral("/intel_backlight/brightness"));
            file.open(QIODevice::ReadOnly | QIODevice::Text);
            const int raw = QString::fromUtf8(file.readAll()).trimmed().toInt();
            check(raw == 550, QStringLiteral("the page's slider wrote %1 of 1000").arg(raw));
        }
    }

    // ---- resolution: the session's own mode list, and a refusal said out loud
    {
        const QByteArray wlrJson = R"([
            {"name":"eDP-1","enabled":true,"modes":[
              {"width":1920,"height":1080,"refresh":60.000000,"current":true,"preferred":true},
              {"width":1280,"height":720,"refresh":59.940000,"current":false,"preferred":false}
            ]},
            {"name":"HDMI-A-1","enabled":false,"modes":[
              {"width":1024,"height":768,"refresh":60.000000,"current":false,"preferred":true}
            ]}
        ])";
        QString parseError;
        const QVector<sakhr::display::Output> wlr =
            sakhr::display::parseWlrRandr(wlrJson, &parseError);
        check(wlr.size() == 2 && wlr.first().name == QStringLiteral("eDP-1"),
              QStringLiteral("wlr-randr's JSON gives %1 output(s), first %2")
                  .arg(wlr.size())
                  .arg(wlr.isEmpty() ? QString() : wlr.first().name));
        if (!wlr.isEmpty()) {
            const sakhr::display::Output &first = wlr.first();
            check(first.modes.size() == 2, QStringLiteral("eDP-1 has 2 modes"));
            check(first.currentMode().width == 1920 && first.currentMode().height == 1080,
                  QStringLiteral("the current mode reads as %1").arg(first.currentMode().label()));
            check(first.modes.at(1).label() == QStringLiteral("1280x720 · 60 Hz"),
                  QStringLiteral("a mode labels as %1").arg(first.modes.at(1).label()));
        }

        const QString xrandrText = QStringLiteral(
            "Screen 0: minimum 8 x 8, current 1920 x 1080, maximum 32767 x 32767\n"
            "eDP-1 connected primary 1920x1080+0+0 (normal left inverted right x axis y axis) 344mm x 194mm\n"
            "   1920x1080     60.00*+  59.97\n"
            "   1280x720      59.94\n"
            "HDMI-1 disconnected (normal left inverted right x axis y axis)\n");
        const QVector<sakhr::display::Output> xr = sakhr::display::parseXrandr(xrandrText);
        check(xr.size() == 1 && xr.first().name == QStringLiteral("eDP-1"),
              QStringLiteral("xrandr's text gives %1 connected output(s)").arg(xr.size()));
        if (!xr.isEmpty()) {
            check(xr.first().modes.size() == 2, QStringLiteral("eDP-1 has 2 modes in xrandr too"));
            check(xr.first().currentMode().width == 1920,
                  QStringLiteral("xrandr's star marks the current mode (%1)")
                      .arg(xr.first().currentMode().label()));
        }


        // The page now sees the stand-in session's three modes.
        ScreenPage *screen = window.screenPage();
        check(screen && screen->hasOutputs() && screen->modeCount() == 3,
              QStringLiteral("الشاشة lists the session's %1 modes on %2")
                  .arg(screen ? screen->modeCount() : 0)
                  .arg(screen ? screen->outputName() : QString()));

        // A mode the session refuses is reported, not swallowed, and the list
        // goes back to the mode that is actually running.
        if (screen && screen->modeCount() == 3) {
            const bool applied = screen->applyMode(1, 15);
            check(!applied && screen->lastModeError().contains(QStringLiteral("cannot apply mode")),
                  QStringLiteral("a refused mode is reported: %1").arg(screen->lastModeError()));
        }

        // The countdown: with a one-second timer and nobody to confirm, the old
        // mode is put back by itself.
        if (screen && screen->modeCount() == 3) {
            const QString log = root_ + QStringLiteral("/bin/calls.log");
            QFile::remove(log);
            const bool applied = screen->applyMode(2, 1);
            QFile calls(log);
            calls.open(QIODevice::ReadOnly | QIODevice::Text);
            const QString recorded = QString::fromUtf8(calls.readAll());
            check(!applied, QStringLiteral("an unconfirmed mode change reports that it was reverted"));
            check(recorded.contains(QStringLiteral("1024x768")),
                  QStringLiteral("the new mode was asked for"));
            check(recorded.contains(QStringLiteral("1920x1080")),
                  QStringLiteral("the old mode was put back on timeout"));
        }

        // No tool on this machine: the page must say so rather than pretend.
        QString refusal;
        const bool applied = sakhr::display::setMode(wlr.isEmpty() ? sakhr::display::Output()
                                                                   : wlr.first(),
                                                     sakhr::display::Mode(), &refusal);
        if (!sakhr::display::hasTool()) {
            check(!applied && !refusal.isEmpty(),
                  QStringLiteral("a mode change with no tool is refused and reported: %1")
                      .arg(refusal));
        }
    }

    // ---- الشبكة: the manager, the cable and the radios ---------------------
    {
        // nmcli's terse output escapes a colon inside a field, which is how a
        // network called "Cafe:Guest" arrives.
        const QVector<sakhr::network::WifiNetwork> parsed =
            sakhr::network::parseNmcliWifi(QStringLiteral(
                "*:Cafe\\:Guest:74:WPA2\n:Neighbour:41:WPA2\n:Coffee:33:\n"));
        check(parsed.size() == 3, QStringLiteral("nmcli's list gives %1 network(s)").arg(parsed.size()));
        if (parsed.size() == 3) {
            check(parsed.at(0).ssid == QStringLiteral("Cafe:Guest"),
                  QStringLiteral("an escaped colon comes back as one name (%1)").arg(parsed.at(0).ssid));
            check(parsed.at(0).connected && parsed.at(0).secure && parsed.at(0).signal == 74,
                  QStringLiteral("the in-use network reads as connected, secured, 74%"));
            check(!parsed.at(2).secure,
                  QStringLiteral("an open network reads as open"));
        }

        check(sakhr::network::backendTool() == QStringLiteral("nmcli"),
              QStringLiteral("the manager in PATH is found (%1)").arg(sakhr::network::backendTool()));

        // The cable comes from the kernel's own tree, and the loopback is not a
        // cable anyone plugs in.
        const QVector<sakhr::network::Interface> interfaces = sakhr::network::interfaces();
        check(interfaces.size() == 2,
              QStringLiteral("the tree gives %1 interface(s), loopback left out").arg(interfaces.size()));
        bool sawCable = false;
        for (const sakhr::network::Interface &interface : interfaces) {
            if (interface.name == QStringLiteral("enp1s0"))
                sawCable = interface.carrier && !interface.wireless
                           && interface.state() == QStringLiteral("متصل");
        }
        check(sawCable, QStringLiteral("enp1s0 reads as a cable that is plugged in"));

        NetworkPage *page = window.networkPage();
        check(page && page->wifiCount() == 3,
              QStringLiteral("الشبكة lists the manager's %1 networks").arg(page ? page->wifiCount() : 0));
        check(page && page->wifiSummary() == QStringLiteral("متصل بـ Cafe:Guest"),
              QStringLiteral("الشبكة says which network is up (%1)")
                  .arg(page ? page->wifiSummary() : QString()));

        if (page && page->wifiCount() == 3) {
            // A refusal is reported, in the manager's words, and nothing is
            // claimed to be connected.
            const bool joined = page->join(2, QString());
            check(!joined && page->lastWifiError().contains(QStringLiteral("Coffee")),
                  QStringLiteral("a refused network is reported: %1").arg(page->lastWifiError()));

            // A passphrase reaches nmcli on stdin, never in argv.
            const QString argvLog = root_ + QStringLiteral("/bin/calls.log");
            const QString stdinLog = root_ + QStringLiteral("/bin/stdin.log");
            QFile::remove(argvLog);
            QFile::remove(stdinLog);
            const QString secret = QStringLiteral("kalam-sekrit-123");
            const bool ok = page->join(1, secret);
            QFile argvFile(argvLog);
            argvFile.open(QIODevice::ReadOnly | QIODevice::Text);
            const QString argv = QString::fromUtf8(argvFile.readAll());
            QFile stdinFile(stdinLog);
            stdinFile.open(QIODevice::ReadOnly | QIODevice::Text);
            const QString onStdin = QString::fromUtf8(stdinFile.readAll());
            check(ok, QStringLiteral("a network the manager accepts reports success"));
            check(!argv.contains(secret),
                  QStringLiteral("the passphrase is not in nmcli's argv"));
            check(onStdin.contains(secret),
                  QStringLiteral("the passphrase reaches nmcli on stdin"));
            check(page->wifiSummary() == QStringLiteral("متصل بـ Neighbour"),
                  QStringLiteral("after joining, the page names the network it is on (%1)")
                      .arg(page->wifiSummary()));
        }

        // Airplane mode: rfkill's soft block, written straight to the device.
        const QVector<sakhr::network::Radio> radios = sakhr::network::radios();
        check(radios.size() == 2, QStringLiteral("the rfkill tree gives %1 radio(s)").arg(radios.size()));
        check(!sakhr::network::airplaneMode(), QStringLiteral("airplane mode reads as off to start with"));
        QString radioError;
        check(sakhr::network::setAirplaneMode(true, &radioError),
              QStringLiteral("airplane mode on is written to the rfkill device"));
        QFile deviceFile(root_ + QStringLiteral("/rfkill-device"));
        deviceFile.open(QIODevice::ReadOnly);
        const QByteArray events = deviceFile.readAll();
        check(events.size() == 16,
              QStringLiteral("one 8-byte event per radio (%1 bytes)").arg(events.size()));
        check(events.size() == 16 && static_cast<unsigned char>(events.at(5)) == 2
                  && static_cast<unsigned char>(events.at(6)) == 1
                  && static_cast<unsigned char>(events.at(4)) == 1,
              QStringLiteral("the first event is a soft block on the wi-fi radio"));
        // The kernel's own tree is what the page reads back: once the radios say
        // blocked, the page agrees.
        const QString radiosRoot = root_ + QStringLiteral("/rfkill");
        write(radiosRoot + QStringLiteral("/rfkill0/soft"), "1");
        write(radiosRoot + QStringLiteral("/rfkill1/soft"), "1");
        check(sakhr::network::airplaneMode(),
              QStringLiteral("every radio soft-blocked reads as airplane mode on"));
        check(page && page->setAirplane(true) && page->airplane(),
              QStringLiteral("the page's switch and rfkill agree once the tree says blocked"));

        // A machine with no rfkill device: the write is refused and reported,
        // not silently dropped.
        qputenv("SAKHR_RFKILL_DEVICE", "/nonexistent/rfkill");
        QString missing;
        // The call goes first: argument order is not specified, and building the
        // message from a QString the condition is about to fill reads it empty.
        const bool wrote = sakhr::network::setAirplaneMode(true, &missing);
        check(!wrote && !missing.isEmpty(),
              QStringLiteral("a missing rfkill device is refused and reported: %1").arg(missing));
        qputenv("SAKHR_RFKILL_DEVICE", (root_ + QStringLiteral("/rfkill-device")).toUtf8());
    }

    // ---- الشريط: the panel's two buttons -----------------------------------
    {
        PanelPage *page = window.panelPage();
        check(page && page->programCount() == 2,
              QStringLiteral("الشريط lists the machine's %1 visible programs, hidden ones left out")
                  .arg(page ? page->programCount() : 0));
        if (page) {
            check(page->pinnedSlot(0) && page->pinnedSlot(1),
                  QStringLiteral("both buttons have a picker"));
            // A choice lands in the store the panel reads.
            page->setPinnedChoice(0, QStringLiteral("firefox"));
            check(conf().value(QStringLiteral("panel/pinned0")).toString() == QStringLiteral("firefox"),
                  QStringLiteral("the first button is written to settings.conf"));
            check(page->pinnedChoice(0) == QStringLiteral("firefox"),
                  QStringLiteral("and the picker shows it"));
            // «فارغ» means no button, and it clears the key rather than leaving
            // the old program behind.
            page->setPinnedChoice(0, QString());
            check(conf().value(QStringLiteral("panel/pinned0")).toString().isEmpty(),
                  QStringLiteral("an empty slot clears the button"));
            // The Arabic name survives the trip through the entry.
            page->setPinnedChoice(1, QStringLiteral("sakhr-filemanager"));
            check(page->pinnedChoice(1) == QStringLiteral("sakhr-filemanager"),
                  QStringLiteral("the second button takes the file manager"));
        }
    }

    // ---- الحساب: the local account, and a name that is not "user" ----------
    {
        AccountPage *page = window.accountPage();
        check(page && !page->loginName().isEmpty(),
              QStringLiteral("الحساب reads the login name from the system (%1)")
                  .arg(page ? page->loginName() : QString()));

        if (page) {
            // An Arabic name with a space in it, typed into a field that runs
            // right to left, stored and read back letter for letter.
            const QString arabic = QString::fromUtf8("سالم عبد الله");
            page->setNameText(arabic);
            check(page->nameText() == arabic,
                  QStringLiteral("an Arabic name survives as typed (%1)").arg(page->nameText()));
            check(page->nameField() && page->nameField()->layoutDirection() == Qt::RightToLeft,
                  QStringLiteral("the name field types right to left"));

            const QString latin = QStringLiteral("Sakhr User");
            page->setNameText(latin);
            check(page->nameText() == latin,
                  QStringLiteral("a name with a space keeps it (%1)").arg(page->nameText()));
            check(page->nameText().contains(QLatin1Char(' ')),
                  QStringLiteral("the space inside the name is not trimmed"));

            page->setNameText(QStringLiteral("  ") + arabic + QStringLiteral("  "));
            check(page->nameText() == arabic,
                  QStringLiteral("only the ends are trimmed (%1)").arg(page->nameText()));

            // It lands in the store the panel and the start menu read, not only
            // in the field.
            const QSettings stored = conf();
            const QString saved = stored.value(QStringLiteral("account/name")).toString();
            check(saved == arabic,
                  QStringLiteral("the name is written to settings.conf (%1)").arg(saved));
            check(page->pictureState() == QStringLiteral("لا توجد صورة")
                      || page->pictureState() == QStringLiteral("توجد صورة"),
                  QStringLiteral("الحساب reports whether there is a picture (%1)")
                      .arg(page->pictureState()));
        }
    }

    // ---- the stub pages say what they will hold ---------------------------
    const QString screenText = allText(window.pageAt(2));
    const QString panelText = allText(window.pageAt(3));
    const QString network = allText(window.pageAt(4));
    const QString account = allText(window.pageAt(5));
    check(screenText.contains(QStringLiteral("السطوع"))
              && screenText.contains(QStringLiteral("الدقة")),
          QStringLiteral("الشاشة shows السطوع and الدقة"));
    check(network.contains(QStringLiteral("الواي فاي"))
              && network.contains(QStringLiteral("وضع الطيران"))
              && network.contains(QStringLiteral("البروكسي")),
          QStringLiteral("الشبكة holds wi-fi, the cable, airplane mode and the proxy row"));
    check(panelText.contains(QStringLiteral("الزر الأول"))
              && panelText.contains(QStringLiteral("الزر الثاني")),
          QStringLiteral("الشريط holds the panel's two buttons"));
    check(account.contains(QStringLiteral("كلمة السر"))
              && account.contains(QStringLiteral("اسم الحساب")),
          QStringLiteral("الحساب holds the password row and the login name"));
    check(account.contains(QStringLiteral("لم يُنجز بعد")),
          QStringLiteral("the row that is not built yet says so (الدخول التلقائي)"));

    // ---- عن صخر names the two versions ------------------------------------
    window.showCategory(7);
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
