#pragma once

#include <QWidget>

#include "core/display.h"
#include "core/network.h"
#include "core/programs.h"

class QAbstractButton;
class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class QHBoxLayout;

namespace sakhr {
class SettingsStore;
}

class QLabel;

namespace sakhr::settings {

// The label a settings row is built from, so the check renders the same widget
// the window shows rather than a copy of it.
QLabel *makeRowLabel(const QString &content);

class ToggleSwitch;
class TokenSlider;

// A page is a title, a subtitle, then rows separated by a hairline, then the
// note the concept puts at the bottom. The pages that are still stubs say what
// they will hold instead of pretending to hold it.
class SettingsPage : public QWidget
{
    Q_OBJECT
public:
    explicit SettingsPage(const QString &title, const QString &subtitle,
                          QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

    QVBoxLayout *column_ = nullptr;

    void addDivider();
    void addNote(const QString &text);
    // A row: the label and the description on the right, the control on the
    // left. The control may be null.
    QHBoxLayout *addRow(const QString &label, const QString &description, QWidget *control);
    // A tighter row for the About page's facts: name on the right, value on the
    // left, no description.
    QHBoxLayout *addCompactRow(const QString &label, QWidget *value);
    // The same, for a control that needs the whole width under the text.
    void addWideRow(const QString &label, const QString &description, QWidget *control);
};

// المظهر: the two things the concept draws, wired to the shell's settings.
class AppearancePage : public SettingsPage
{
    Q_OBJECT
public:
    explicit AppearancePage(SettingsStore *store, QWidget *parent = nullptr);

    ToggleSwitch *animationSwitch() const { return animation_; }
    TokenSlider *transparencySlider() const { return transparency_; }
    QString animationState() const;

private:
    void syncState();

    SettingsStore *store_ = nullptr;
    ToggleSwitch *animation_ = nullptr;
    TokenSlider *transparency_ = nullptr;
    QLabel *animationState_ = nullptr;
};

// الألوان والخلفية: the two things the person asked for - the dark set and one
// accent colour, and a picture of their own behind the desktop. Windows 10 keeps
// these on their own pages under Personalisation, and they are on their own page
// here for the same reason: المظهر is about the shell's motion, this one is about
// its colour, and a page that holds both does not fit the concept's window.
class ColoursPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit ColoursPage(SettingsStore *store, QWidget *parent = nullptr);

    ToggleSwitch *darkSwitch() const { return dark_; }
    QString darkState() const;
    QString wallpaperName() const;

signals:
    // The theme changed in a way widgets already built cannot show: the window
    // replaces its pages rather than repaint a stylesheet string that was fixed
    // at construction.
    void appearanceChanged();

private:
    void syncState();
    void applyTheme();

    SettingsStore *store_ = nullptr;
    ToggleSwitch *dark_ = nullptr;
    QLabel *darkState_ = nullptr;
    QLabel *wallpaperValue_ = nullptr;
    QButtonGroup *accentGroup_ = nullptr;
    QButtonGroup *wallpaperGroup_ = nullptr;
};

// عام: the shell's own language, digits and calendar, and the weak-device
// switch that overrules the two appearance controls.
class GeneralPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit GeneralPage(SettingsStore *store, QWidget *parent = nullptr);

    ToggleSwitch *digitsSwitch() const { return digits_; }
    ToggleSwitch *calendarSwitch() const { return calendar_; }
    ToggleSwitch *weakSwitch() const { return weak_; }
    // The word beside the weak-device switch, the same one المظهر puts beside
    // its own switch.
    QString weakState() const;

private:
    SettingsStore *store_ = nullptr;
    ToggleSwitch *digits_ = nullptr;
    ToggleSwitch *calendar_ = nullptr;
    ToggleSwitch *weak_ = nullptr;
    QLabel *weakState_ = nullptr;
};

// عن صخر: the versions, because that is the first thing anyone looks for.
class AboutPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit AboutPage(QWidget *parent = nullptr);

    QString value(const QString &key) const;
    QStringList keys() const { return keys_; }

private:
    void addFact(const QString &label, const QString &value);

    QStringList keys_;
    QHash<QString, QString> values_;
};

// الشاشة: the panel's own brightness, through the kernel's backlight device,
// and the mode the screen is running. No daemon and no dependency; a machine
// with no backlight says so instead of showing a slider that does nothing.
class ScreenPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit ScreenPage(QWidget *parent = nullptr);

    bool hasBacklight() const { return hasBacklight_; }
    QString deviceName() const;
    int brightnessPercent() const;
    void setBrightnessPercent(int percent);
    QString modeSummary() const;
    // The line the page shows under السطوع when there is no device.
    QString noBacklightText() const;

    // Resolution: the mode list from the session, and the guarded setter.
    bool hasOutputs() const { return !outputs_.isEmpty(); }
    int modeCount() const;
    QString outputName() const;
    // Applies a mode with the 15-second countdown; returns true only when the
    // person confirmed they can see it.
    bool applyMode(int index, int seconds = 15);
    // The last thing the session said when it refused a mode, for the page and
    // for the check.
    QString lastModeError() const { return lastModeError_; }

private:
    void applyBrightness(int percent);

    sakhr::display::Backlight device_;
    bool hasBacklight_ = false;
    TokenSlider *brightness_ = nullptr;
    QLabel *brightnessValue_ = nullptr;
    QLabel *mode_ = nullptr;
    QComboBox *modes_ = nullptr;
    QVector<sakhr::display::Output> outputs_;
    sakhr::display::Output output_;
    QString lastModeError_;
};

// الشبكة: what the kernel says about the interfaces, the distro's manager for
// the Wi-Fi list, and rfkill for airplane mode. The proxy row is not built yet
// and says so instead of pretending to hold it.
class NetworkPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit NetworkPage(QWidget *parent = nullptr);

    QString backendName() const { return backendTool_; }
    int wifiCount() const { return networks_.size(); }
    QString wifiSummary() const;
    // Joins the network at `index`. The passphrase goes in on stdin. False, with
    // lastWifiError() filled, when the manager refuses it.
    bool join(int index, const QString &passphrase);
    QString lastWifiError() const { return lastWifiError_; }
    bool airplane() const;
    bool setAirplane(bool on);
    QStringList interfaceLines() const { return interfaceLines_; }
    ToggleSwitch *airplaneSwitch() const { return airplane_; }

private:
    void syncCombo();

    QString backendTool_;
    QVector<sakhr::network::WifiNetwork> networks_;
    QStringList interfaceLines_;
    QString lastWifiError_;
    QComboBox *wifi_ = nullptr;
    QLabel *wifiState_ = nullptr;
    QLabel *airplaneNote_ = nullptr;
    ToggleSwitch *airplane_ = nullptr;
    bool reverting_ = false;
};

// الحساب: the local account. The name here is the one the shell shows, so it is
// stored exactly as typed, Arabic or Latin, with its spaces; the login name is
// the system's and is only read. Nothing cloud, nothing synced.
class AccountPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit AccountPage(SettingsStore *store, QWidget *parent = nullptr);

    QString loginName() const { return login_; }
    QString nameText() const;
    // Commits a typed name, trimmed at the ends only: the spaces inside a name
    // are the person's, and so is every letter.
    void setNameText(const QString &name);
    QString pictureState() const { return picture_; }
    QLineEdit *nameField() const { return name_; }

private:
    SettingsStore *store_ = nullptr;
    QString login_;
    QString picture_;
    QLineEdit *name_ = nullptr;
};

// الشريط: the panel itself. The two buttons it carries and, later, the clock's
// format and what the tray shows. It exists as its own page because عام is full
// and a full page is one where the next feature breaks something already
// approved.
class PanelPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit PanelPage(SettingsStore *store, QWidget *parent = nullptr);

    // The command each button runs, empty for a slot with no button.
    QString pinnedChoice(int index) const;
    void setPinnedChoice(int index, const QString &command);
    QComboBox *pinnedSlot(int index) const;
    int programCount() const { return programs_.size(); }

private:
    SettingsStore *store_ = nullptr;
    QVector<QComboBox *> pinned_;
    QVector<sakhr::programs::Program> programs_;
};

// الاختصارات: what the shell actually binds. It reads the table the shell
// installs its grabs from (core/shortcuts.h), so the page cannot list a shortcut
// the desktop does not answer to. A row that cannot be read from that table is
// not on this page.
class ShortcutsPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit ShortcutsPage(QWidget *parent = nullptr);
    // The ids it listed, so a check can compare them with the shell's table.
    QStringList listedIds() const { return listed_; }

private:
    QStringList listed_;
};

// A page that is not built yet, and says so.
class StubPage : public SettingsPage
{
    Q_OBJECT
public:
    explicit StubPage(const QString &title, const QString &subtitle, const QString &what,
                      QWidget *parent = nullptr);
};

} // namespace sakhr::settings
