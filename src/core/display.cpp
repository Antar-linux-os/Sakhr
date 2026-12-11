#include "core/display.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QScreen>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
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

// ---- outputs and modes ------------------------------------------------------

QString Mode::label() const
{
    return QStringLiteral("%1x%2 · %3 Hz").arg(width).arg(height).arg(qRound(refresh));
}

QString Mode::argument() const
{
    return QStringLiteral("%1x%2").arg(width).arg(height);
}

bool Mode::operator==(const Mode &other) const
{
    return width == other.width && height == other.height
           && qRound(refresh) == qRound(other.refresh);
}

Mode Output::currentMode() const
{
    for (const Mode &mode : modes) {
        if (mode.current)
            return mode;
    }
    return modes.isEmpty() ? Mode() : modes.first();
}

QString toolName()
{
    const bool wayland = !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY");
    const QString wlr = QStandardPaths::findExecutable(QStringLiteral("wlr-randr"));
    const QString xr = QStandardPaths::findExecutable(QStringLiteral("xrandr"));
    if (wayland)
        return !wlr.isEmpty() ? wlr : (QStandardPaths::findExecutable(QStringLiteral("wlr-randr")));
    if (!xr.isEmpty())
        return xr;
    return wlr;
}

bool hasTool()
{
    return !toolName().isEmpty();
}

QVector<Output> parseWlrRandr(const QByteArray &json, QString *error)
{
    QVector<Output> result;
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(json, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = parseError.errorString();
        return result;
    }
    const QJsonArray outputs = document.array();
    for (const QJsonValue &value : outputs) {
        const QJsonObject object = value.toObject();
        Output output;
        output.name = object.value(QStringLiteral("name")).toString();
        const QJsonArray modes = object.value(QStringLiteral("modes")).toArray();
        for (const QJsonValue &modeValue : modes) {
            const QJsonObject modeObject = modeValue.toObject();
            Mode mode;
            mode.width = modeObject.value(QStringLiteral("width")).toInt();
            mode.height = modeObject.value(QStringLiteral("height")).toInt();
            mode.refresh = modeObject.value(QStringLiteral("refresh")).toDouble();
            mode.current = modeObject.value(QStringLiteral("current")).toBool();
            mode.preferred = modeObject.value(QStringLiteral("preferred")).toBool();
            if (mode.width > 0 && mode.height > 0)
                output.modes.append(mode);
        }
        if (!output.name.isEmpty() && !output.modes.isEmpty())
            result.append(output);
    }
    return result;
}

QVector<Output> parseXrandr(const QString &text)
{
    // xrandr --query: a screen line, then one line per output, then its modes
    // indented, the current one marked with * and the preferred with +.
    QVector<Output> result;
    Output current;
    bool inOutput = false;
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.isEmpty())
            continue;
        if (!line.startsWith(QLatin1Char(' ')) && !line.startsWith(QLatin1Char('\t'))) {
            if (line.startsWith(QStringLiteral("Screen ")) || line.startsWith(QStringLiteral("Monitors:")))
                continue;
            if (inOutput && !current.modes.isEmpty())
                result.append(current);
            current = Output();
            inOutput = true;
            // The output name is the first token; "connected" or "disconnected"
            // follows it.
            const QStringList tokens = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (!tokens.isEmpty())
                current.name = tokens.first();
            if (line.contains(QStringLiteral(" disconnected"))) {
                inOutput = false;
                continue;
            }
            continue;
        }
        if (!inOutput)
            continue;
        const QString trimmed = line.trimmed();
        const QStringList tokens = trimmed.split(QRegularExpression(QStringLiteral("\\s+")),
                                                 Qt::SkipEmptyParts);
        if (tokens.isEmpty())
            continue;
        const QStringList size = tokens.first().split(QLatin1Char('x'));
        if (size.size() != 2)
            continue;
        bool okWidth = false;
        bool okHeight = false;
        const int width = size.at(0).toInt(&okWidth);
        const int height = size.at(1).toInt(&okHeight);
        if (!okWidth || !okHeight)
            continue;
        const bool currentMode = trimmed.contains(QLatin1Char('*'));
        const bool preferred = trimmed.contains(QLatin1Char('+'));
        qreal refresh = 0;
        if (tokens.size() > 1) {
            QString rate = tokens.at(1);
            rate.remove(QLatin1Char('*'));
            rate.remove(QLatin1Char('+'));
            refresh = rate.toDouble();
        }
        Mode mode;
        mode.width = width;
        mode.height = height;
        mode.refresh = refresh;
        mode.current = currentMode;
        mode.preferred = preferred;
        current.modes.append(mode);
    }
    if (inOutput && !current.modes.isEmpty())
        result.append(current);
    return result;
}

QVector<Output> outputs(QString *error)
{
    const QString tool = toolName();
    if (tool.isEmpty()) {
        if (error)
            *error = QStringLiteral("no wlr-randr and no xrandr on this machine");
        return QVector<Output>();
    }
    QProcess process;
    const bool wlr = tool.endsWith(QStringLiteral("wlr-randr"));
    process.start(tool, wlr ? QStringList{QStringLiteral("--json")} : QStringList());
    if (!process.waitForFinished(4000)) {
        process.kill();
        if (error)
            *error = QStringLiteral("%1 did not answer").arg(tool);
        return QVector<Output>();
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error)
            *error = QString::fromUtf8(process.readAllStandardError()).trimmed();
        return QVector<Output>();
    }
    const QByteArray out = process.readAllStandardOutput();
    return wlr ? parseWlrRandr(out, error) : parseXrandr(QString::fromUtf8(out));
}

bool setMode(const Output &output, const Mode &mode, QString *error)
{
    const QString tool = toolName();
    if (tool.isEmpty()) {
        if (error)
            *error = QStringLiteral("no wlr-randr and no xrandr on this machine");
        return false;
    }
    QStringList arguments;
    if (tool.endsWith(QStringLiteral("wlr-randr"))) {
        arguments << QStringLiteral("--output") << output.name << QStringLiteral("--mode")
                  << QStringLiteral("%1x%2@%3Hz")
                         .arg(mode.width)
                         .arg(mode.height)
                         .arg(qRound(mode.refresh));
    } else {
        arguments << QStringLiteral("--output") << output.name << QStringLiteral("--mode")
                  << mode.argument();
        if (mode.refresh > 0)
            arguments << QStringLiteral("--rate") << QString::number(mode.refresh, 'f', 2);
    }
    QProcess process;
    process.start(tool, arguments);
    if (!process.waitForFinished(8000)) {
        process.kill();
        if (error)
            *error = QStringLiteral("%1 did not answer").arg(tool);
        return false;
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const QString message = QString::fromUtf8(process.readAllStandardError()).trimmed();
        if (error)
            *error = message.isEmpty() ? QStringLiteral("%1 refused the mode").arg(tool) : message;
        return false;
    }
    return true;
}

bool restoreMode(const Output &output, const Mode &mode)
{
    return setMode(output, mode, nullptr);
}

} // namespace sakhr::display
