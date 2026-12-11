#pragma once

#include <QString>
#include <QVector>

// The machine's own display controls, as the kernel exposes them.
//
// Brightness is read and written through /sys/class/backlight, which every
// laptop and every desktop panel that supports it publishes: no daemon, no
// dependency, and the same code on Wayland and on X11. A machine with no such
// device says so instead of pretending, which is what the Settings page shows.
namespace sakhr::display {

struct Backlight
{
    QString name;   // intel_backlight, amdgpu_bl0, acpi_video0
    int maximum = 0;
    int current = 0;
    bool writable = false;

    bool isValid() const { return maximum > 0; }
    int percent() const;
};

// The root can be pointed somewhere else, which is how the self-test runs
// against a made-up device instead of the build machine's hardware.
QString backlightRoot();

// The first usable device: the one the panel would drive. Empty when there is
// none.
Backlight backlight(const QString &root = QString());
QVector<Backlight> backlights(const QString &root = QString());

// Writes the device's brightness for a percentage, clamped to 1..100: zero on
// most panels is a black screen with no way back.
bool setPercent(const Backlight &device, int percent);

// What the screen is currently set to, for the page's own line of text.
QString currentModeSummary();

// ---- outputs and modes ------------------------------------------------------

// The mode list comes from the session, never from a table we carry: wlr-randr
// on Wayland (wlroots, which is what labwc is), xrandr on X11. Whichever the
// session has is the one that answers; a session with neither says so.
struct Mode
{
    int width = 0;
    int height = 0;
    qreal refresh = 0;
    bool current = false;
    bool preferred = false;

    QString label() const;   // 1920x1080 · 60 Hz
    QString argument() const; // what the tool is asked for
    bool operator==(const Mode &other) const;
};

struct Output
{
    QString name;
    QVector<Mode> modes;

    Mode currentMode() const;
};

QString toolName();          // wlr-randr, xrandr, or empty
bool hasTool();

// Parsers are separate so the self-test can feed them a session's own text.
QVector<Output> parseWlrRandr(const QByteArray &json, QString *error = nullptr);
QVector<Output> parseXrandr(const QString &text);

QVector<Output> outputs(QString *error = nullptr);

// Asks the session for a mode. Returns false and fills `error` when the session
// refuses it; the caller reports that rather than pretending.
bool setMode(const Output &output, const Mode &mode, QString *error = nullptr);

// Puts a mode back without a watchdog, for the restore path.
bool restoreMode(const Output &output, const Mode &mode);

} // namespace sakhr::display
