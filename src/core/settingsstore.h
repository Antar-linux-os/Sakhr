#pragma once

#include <QObject>
#include <QSettings>
#include <QString>

namespace sakhr {

// The one place the shell keeps its state.
//
// Everything lives in $XDG_CONFIG_HOME/sakhr/settings.conf (plain INI), so the
// same values can be shipped pre-set inside an ISO and changed without a GUI,
// as the plan asks. Every surface reads and writes through this class, so the
// panel, the start menu, the quick settings and the Settings app that joins
// later never disagree about what is on.
class SettingsStore : public QObject
{
    Q_OBJECT

public:
    explicit SettingsStore(QObject *parent = nullptr);

    static QString configFilePath();

    // Animation: menu fades, panel slide, notification entry. Off in weak mode.
    bool effectsEnabled() const;
    void setEffectsEnabled(bool enabled);

    // 0 = solid, 100 = the panel and menus are nearly see-through.
    int transparencyPercent() const;
    void setTransparencyPercent(int percent);

    // Weak-device mode: no animation, no transparency, smaller caches.
    bool weakMode() const;
    void setWeakMode(bool enabled);

    // ---- المظهر: the two things the person may change ----------------------
    // The light grey is the default and an absent key means it. The dark set is
    // the same hierarchy turned over; see theme::applyAppearance.
    bool darkMode() const;
    void setDarkMode(bool dark);
    // "#rrggbb". Empty means the edition's own selection blue.
    QString accentColor() const;
    void setAccentColor(const QString &hex);
    // A picture of the person's own, as an absolute path. Empty means the
    // emblem the edition ships. The file is not copied: it is used where it is,
    // so moving or deleting it puts the emblem back rather than a broken
    // desktop, and the window says so.
    QString wallpaperPath() const;
    void setWallpaperPath(const QString &path);

    int panelHeight() const;
    void setPanelHeight(int height);

    // The language's own choices, which the Settings app writes and the panel
    // reads: Arabic-Indic or Latin digits, and a Hijri or Gregorian date.
    bool arabicDigits() const;
    void setArabicDigits(bool enabled);
    bool hijriCalendar() const;
    void setHijriCalendar(bool enabled);

    // The name the shell shows for the local account: the start menu's greeting
    // and the lock screen. The person's own text, stored exactly as typed,
    // Arabic or Latin, spaces and all. Empty means "use the account's own name".
    QString displayName() const;
    void setDisplayName(const QString &name);

    // The two buttons beside the start button, as command lines. Empty means
    // "use what this machine has": a browser if one is installed, and the file
    // manager. A program that is not installed is a failed launch like any
    // other, and the shell says so.
    QString pinnedCommand(int index) const;
    void setPinnedCommand(int index, const QString &command);

    // What weak-device mode is *now*, without writing anything: the stored
    // answer, or the machine's own first-run answer when nothing is stored yet.
    // The session wrapper asks this at login, so asking must not edit the
    // machine's settings.
    bool weakModeNow() const;

    // Switches weak mode on the first time the shell runs on a machine with one
    // CPU or under 2 GB of RAM, and never again: after that the user owns it.
    void applyFirstRunDefaults();
    static bool detectWeakDevice();

signals:
    void effectsEnabledChanged(bool enabled);
    void transparencyPercentChanged(int percent);
    void weakModeChanged(bool enabled);
    void arabicDigitsChanged(bool enabled);
    void hijriCalendarChanged(bool enabled);
    void displayNameChanged(const QString &name);
    void pinnedCommandChanged(int index, const QString &command);
    void darkModeChanged(bool dark);
    void accentColorChanged(const QString &hex);
    void wallpaperPathChanged(const QString &path);

private:
    QSettings m_settings;
};

} // namespace sakhr
