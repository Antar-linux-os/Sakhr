#include "core/display.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QTextStream>

namespace sakhr::display {
namespace {

int readInt(const QString &path, int fallback = 0)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return fallback;
    const QByteArray text = file.readAll().trimmed();
    bool ok = false;
    const int value = text.toInt(&ok);
    return ok ? value : fallback;
}

Backlight readDevice(const QString &root, const QString &name)
{
    Backlight device;
    device.name = name;
    const QString base = root + QLatin1Char('/') + name;
    device.maximum = readInt(base + QStringLiteral("/max_brightness"));
    device.current = readInt(base + QStringLiteral("/brightness"));
    const QFile::Permissions permissions = QFile::permissions(base + QStringLiteral("/brightness"));
    device.writable = permissions.testFlag(QFileDevice::WriteOwner)
                      || permissions.testFlag(QFileDevice::WriteUser);
    if (!device.isValid())
        return Backlight();
    return device;
}

} // namespace

int Backlight::percent() const
{
    if (maximum <= 0)
        return 0;
    return qBound(0, qRound(100.0 * current / maximum), 100);
}

QString backlightRoot()
{
    const QString fromEnvironment = qEnvironmentVariable("SAKHR_BACKLIGHT_ROOT");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    return QStringLiteral("/sys/class/backlight");
}

QVector<Backlight> backlights(const QString &root)
{
    QVector<Backlight> devices;
    const QString base = root.isEmpty() ? backlightRoot() : root;
    const QDir dir(base);
    const QStringList names = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &name : names) {
        const Backlight device = readDevice(base, name);
        if (device.isValid())
            devices.append(device);
    }
    return devices;
}

Backlight backlight(const QString &root)
{
    const QVector<Backlight> devices = backlights(root);
    for (const Backlight &device : devices) {
        if (device.writable)
            return device;
    }
    return devices.isEmpty() ? Backlight() : devices.first();
}

bool setPercent(const Backlight &device, int percent)
{
    if (!device.isValid())
        return false;
    const QString path = backlightRoot() + QLatin1Char('/') + device.name
                         + QStringLiteral("/brightness");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    const int clamped = qBound(1, percent, 100);
    const int raw = qBound(1, qRound(device.maximum * clamped / 100.0), device.maximum);
    const QByteArray text = QByteArray::number(raw) + '\n';
    const bool written = file.write(text) == text.size();
    file.close();
    return written && file.error() == QFileDevice::NoError;
}

QString currentModeSummary()
{
    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen)
        return QString();
    const QSize pixels = screen->size();
    const qreal ratio = screen->devicePixelRatio();
    const QSize physical(qRound(pixels.width() * ratio), qRound(pixels.height() * ratio));
    const qreal refresh = screen->refreshRate();
    return QStringLiteral("%1x%2 · %3 Hz")
        .arg(physical.width())
        .arg(physical.height())
        .arg(qRound(refresh));
}

} // namespace sakhr::display
