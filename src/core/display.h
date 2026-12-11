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

} // namespace sakhr::display
