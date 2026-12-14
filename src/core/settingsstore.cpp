#include "core/settingsstore.h"

#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include "core/programs.h"
#include <QThread>

namespace sakhr {
namespace {

constexpr auto kEffects = "appearance/effects";
constexpr auto kTransparency = "appearance/transparency";
constexpr auto kWeakMode = "appearance/weak_mode";
constexpr auto kPanelHeight = "panel/height";
constexpr auto kFirstRun = "general/first_run_done";
constexpr auto kDisplayName = "account/name";
// Latin digits are the decided default, not Arabic-Indic ones: a person arriving
// from Windows has Latin digits everywhere, and an Arabic-first system that opens
// with ٥ and ٣ in its file sizes reads as harder, not more Arabic. Arabic-Indic
// stays a choice in the settings window, not the opening state. Do not flip this
// default on a hunch.
constexpr auto kArabicDigits = "language/arabic_digits";
constexpr auto kHijriCalendar = "language/hijri_calendar";

constexpr int kDefaultTransparency = 35;
constexpr int kDefaultPanelHeight = 46; // token: panel-height

qint64 totalMemoryKb()
{
    QFile meminfo(QStringLiteral("/proc/meminfo"));
    if (!meminfo.open(QIODevice::ReadOnly | QIODevice::Text))
        return -1;
    while (!meminfo.atEnd()) {
        const QByteArray line = meminfo.readLine();
        if (line.startsWith("MemTotal:")) {
            const QList<QByteArray> parts = line.simplified().split(' ');
            if (parts.size() >= 2)
                return parts.at(1).toLongLong();
        }
    }
    return -1;
}

} // namespace

QString SettingsStore::configFilePath()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return base + QStringLiteral("/sakhr/settings.conf");
}

SettingsStore::SettingsStore(QObject *parent)
    : QObject(parent)
    , m_settings(configFilePath(), QSettings::IniFormat)
{
    const QFileInfo info(configFilePath());
    QDir().mkpath(info.absolutePath());
}

bool SettingsStore::detectWeakDevice()
{
    const int cores = QThread::idealThreadCount();
    const qint64 memory = totalMemoryKb();
    const bool fewCores = cores > 0 && cores < 2;
    const bool littleMemory = memory > 0 && memory < 2 * 1024 * 1024;
    return fewCores || littleMemory;
}

bool SettingsStore::weakModeNow() const
{
    if (m_settings.contains(kWeakMode))
        return m_settings.value(kWeakMode).toBool();
    // Nothing stored yet: the same answer applyFirstRunDefaults() would write,
    // computed and not persisted.
    return detectWeakDevice();
}

void SettingsStore::applyFirstRunDefaults()
{
    if (m_settings.value(kFirstRun, false).toBool())
        return;

    const bool weak = detectWeakDevice();
    m_settings.setValue(kWeakMode, weak);
    if (!m_settings.contains(kTransparency))
        m_settings.setValue(kTransparency, weak ? 0 : kDefaultTransparency);
    if (!m_settings.contains(kEffects))
        m_settings.setValue(kEffects, false);
    // The language choices are written once too, so the file says what the
    // machine does instead of leaving a default for every reader to guess at.
    if (!m_settings.contains(kArabicDigits))
        m_settings.setValue(kArabicDigits, false);
    if (!m_settings.contains(kHijriCalendar))
        m_settings.setValue(kHijriCalendar, false);
    // The two pinned buttons start with something useful on a machine that has
    // never run the shell: a browser if one is installed, and the file manager.
    // Written once, here, so the panel never invents a fallback afterwards and
    // an empty key stays empty.
    if (!m_settings.contains(QStringLiteral("panel/pinned0"))) {
        // Asked of the programs the distro actually installs, through the same
        // module the Settings app lists them with, rather than a guess at what a
        // browser binary is called.
        const QVector<programs::Program> installed = programs::installed();
        QString browser;
        for (const QString &candidate : {QStringLiteral("firefox"), QStringLiteral("chromium"),
                                         QStringLiteral("google-chrome"),
                                         QStringLiteral("epiphany")}) {
            if (!programs::nameFor(candidate, installed).isEmpty()) {
                browser = candidate;
                break;
            }
        }
        m_settings.setValue(QStringLiteral("panel/pinned0"), browser);
    }
    if (!m_settings.contains(QStringLiteral("panel/pinned1"))
        && !QStandardPaths::findExecutable(QStringLiteral("sakhr-filemanager")).isEmpty())
        m_settings.setValue(QStringLiteral("panel/pinned1"), QStringLiteral("sakhr-filemanager"));

    m_settings.setValue(kFirstRun, true);
    m_settings.sync();
}

bool SettingsStore::effectsEnabled() const
{
    if (weakMode())
        return false;
    return m_settings.value(kEffects, false).toBool();
}

void SettingsStore::setEffectsEnabled(bool enabled)
{
    if (effectsEnabled() == enabled && m_settings.value(kEffects, false).toBool() == enabled)
        return;
    m_settings.setValue(kEffects, enabled);
    m_settings.sync();
    emit effectsEnabledChanged(enabled);
}

int SettingsStore::transparencyPercent() const
{
    if (weakMode())
        return 0;
    const int value = m_settings.value(kTransparency, kDefaultTransparency).toInt();
    return qBound(0, value, 100);
}

void SettingsStore::setTransparencyPercent(int percent)
{
    const int clamped = qBound(0, percent, 100);
    if (transparencyPercent() == clamped)
        return;
    m_settings.setValue(kTransparency, clamped);
    m_settings.sync();
    emit transparencyPercentChanged(clamped);
}

bool SettingsStore::weakMode() const
{
    return m_settings.value(kWeakMode, false).toBool();
}

void SettingsStore::setWeakMode(bool enabled)
{
    if (weakMode() == enabled)
        return;
    m_settings.setValue(kWeakMode, enabled);
    m_settings.sync();
    emit weakModeChanged(enabled);
}

int SettingsStore::panelHeight() const
{
    const int value = m_settings.value(kPanelHeight, kDefaultPanelHeight).toInt();
    return qBound(32, value, 96);
}

void SettingsStore::setPanelHeight(int height)
{
    m_settings.setValue(kPanelHeight, qBound(32, height, 96));
    m_settings.sync();
}

QString SettingsStore::displayName() const
{
    return m_settings.value(kDisplayName, QString()).toString();
}

void SettingsStore::setDisplayName(const QString &name)
{
    if (displayName() == name)
        return;
    m_settings.setValue(kDisplayName, name);
    m_settings.sync();
    emit displayNameChanged(name);
}

bool SettingsStore::arabicDigits() const
{
    // Off unless the person turns it on: Latin digits are the decided default,
    // and a shell that starts in Arabic-Indic digits has changed a number the
    // person never asked it to change.
    return m_settings.value(kArabicDigits, false).toBool();
}

void SettingsStore::setArabicDigits(bool enabled)
{
    if (arabicDigits() == enabled)
        return;
    m_settings.setValue(kArabicDigits, enabled);
    m_settings.sync();
    emit arabicDigitsChanged(enabled);
}

bool SettingsStore::hijriCalendar() const
{
    return m_settings.value(kHijriCalendar, false).toBool();
}

void SettingsStore::setHijriCalendar(bool enabled)
{
    if (hijriCalendar() == enabled)
        return;
    m_settings.setValue(kHijriCalendar, enabled);
    m_settings.sync();
    emit hijriCalendarChanged(enabled);
}

bool SettingsStore::darkMode() const
{
    return m_settings.value(QStringLiteral("appearance/dark"), false).toBool();
}

void SettingsStore::setDarkMode(bool dark)
{
    if (darkMode() == dark)
        return;
    m_settings.setValue(QStringLiteral("appearance/dark"), dark);
    m_settings.sync();
    emit darkModeChanged(dark);
}

QString SettingsStore::accentColor() const
{
    const QString stored = m_settings.value(QStringLiteral("appearance/accent"), QString()).toString();
    return QColor(stored).isValid() ? stored : QString();
}

void SettingsStore::setAccentColor(const QString &hex)
{
    if (accentColor() == hex)
        return;
    m_settings.setValue(QStringLiteral("appearance/accent"), hex);
    m_settings.sync();
    emit accentColorChanged(hex);
}

QString SettingsStore::wallpaperPath() const
{
    return m_settings.value(QStringLiteral("desktop/wallpaper"), QString()).toString();
}

void SettingsStore::setWallpaperPath(const QString &path)
{
    if (wallpaperPath() == path)
        return;
    m_settings.setValue(QStringLiteral("desktop/wallpaper"), path);
    m_settings.sync();
    emit wallpaperPathChanged(path);
}

QString SettingsStore::pinnedCommand(int index) const
{
    // The Settings app writes this file from another process, so the panel asks
    // for the current text rather than the copy this process read at startup.
    // Without the sync a live change never reaches the bar: the value is read
    // once and the file is never looked at again.
    const_cast<QSettings &>(m_settings).sync();
    return m_settings.value(QStringLiteral("panel/pinned%1").arg(index), QString()).toString();
}

void SettingsStore::setPinnedCommand(int index, const QString &command)
{
    if (pinnedCommand(index) == command)
        return;
    m_settings.setValue(QStringLiteral("panel/pinned%1").arg(index), command);
    // The panel reads these on its own timer, so a sync here is what makes the
    // button change without waiting for a restart.
    m_settings.sync();
    emit pinnedCommandChanged(index, command);
}

} // namespace sakhr
