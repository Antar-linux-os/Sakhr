#include "core/systemstate.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QVector>

#include "core/network.h"
#include <QRegularExpression>
#include <QStringList>

namespace sakhr {
namespace {

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll()).trimmed();
}

// A short, fixed command with a short deadline: the panel asks for this a few
// times a minute and must never block on a wedged sound server.
QString run(const QString &program, const QStringList &arguments)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(600)) {
        process.kill();
        process.waitForFinished(100);
        return QString();
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
        return QString();
    return QString::fromUtf8(process.readAllStandardOutput());
}

// Signal strength is the one network fact the shell's network module does not
// read: network::interfaces() says which links exist, which are wireless and
// which are up, but not how strong the wireless signal is, and the tray's mark
// needs that. So this is the only place in the shell that parses
// /proc/net/wireless, and it exists for that gap alone - not as a second source
// for the interface list.
int wifiBars(const QString &interface)
{
    for (const QString &line : readFile(QStringLiteral("/proc/net/wireless")).split(QLatin1Char('\n'))) {
        if (!line.startsWith(interface + QLatin1Char(':')))
            continue;
        // "wlan0: 0000 65. -45. ..." - the second number is link quality out of 70.
        const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                             Qt::SkipEmptyParts);
        if (parts.size() < 4)
            return 1;
        QString quality = parts.at(2);
        quality.remove(QLatin1Char('.'));
        bool ok = false;
        const int value = quality.toInt(&ok);
        if (!ok)
            return 1;
        return value >= 70 ? 4 : value >= 55 ? 3 : value >= 35 ? 2 : 1;
    }
    return 1;
}

void readNetwork(TrayState &state)
{
    const QVector<network::Interface> links = network::interfaces();
    if (links.isEmpty())
        return;
    state.knownNetwork = true;
    for (const network::Interface &link : links) {
        if (!link.up)
            continue;
        state.online = true;
        state.networkName = link.name;
        if (link.wireless)
            state.wifiBars = wifiBars(link.name);
        return;
    }
}

void readVolume(TrayState &state)
{
    // PipeWire first (wpctl answers both questions at once), then PulseAudio.
    const QString wireplumber = run(QStringLiteral("wpctl"),
                                    {QStringLiteral("get-volume"),
                                     QStringLiteral("@DEFAULT_AUDIO_SINK@")});
    if (wireplumber.contains(QLatin1String("Volume:"))) {
        const QStringList parts = wireplumber.split(QRegularExpression(QStringLiteral("\\s+")),
                                                   Qt::SkipEmptyParts);
        if (parts.size() >= 2) {
            bool ok = false;
            const double value = parts.at(1).toDouble(&ok);
            if (ok) {
                const int percent = int(value * 100.0 + 0.5);
                state.volume = qBound(0, percent, 150);
                state.knownVolume = true;
            }
        }
        state.muted = wireplumber.contains(QLatin1String("[MUTED]"));
        return;
    }

    const QString pulse = run(QStringLiteral("pactl"),
                              {QStringLiteral("get-sink-volume"), QStringLiteral("@DEFAULT_SINK@")});
    static const QRegularExpression percent(QStringLiteral("(\\d+)%"));
    const QRegularExpressionMatch match = percent.match(pulse);
    if (match.hasMatch()) {
        state.volume = match.captured(1).toInt();
        state.knownVolume = true;
    }
    const QString mute = run(QStringLiteral("pactl"),
                             {QStringLiteral("get-sink-mute"), QStringLiteral("@DEFAULT_SINK@")});
    if (mute.contains(QLatin1String("yes")))
        state.muted = true;
}

// One fixed command with a short deadline; false when it refuses or is missing.
bool runQuiet(const QString &program, const QStringList &arguments)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForFinished(900)) {
        process.kill();
        process.waitForFinished(100);
        return false;
    }
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

bool haveTool(const QString &program)
{
    return !QStandardPaths::findExecutable(program).isEmpty();
}

} // namespace

bool SystemState::mixerAvailable()
{
    return haveTool(QStringLiteral("wpctl")) || haveTool(QStringLiteral("pactl"));
}

bool SystemState::setVolume(int percent)
{
    const QString value = QString::number(qBound(0, percent, 150));
    if (haveTool(QStringLiteral("wpctl"))
        && runQuiet(QStringLiteral("wpctl"),
                    {QStringLiteral("set-volume"), QStringLiteral("@DEFAULT_AUDIO_SINK@"),
                     value + QLatin1Char('%')}))
        return true;
    if (haveTool(QStringLiteral("pactl")))
        return runQuiet(QStringLiteral("pactl"),
                        {QStringLiteral("set-sink-volume"), QStringLiteral("@DEFAULT_SINK@"),
                         value + QLatin1Char('%')});
    return false;
}

bool SystemState::setMuted(bool muted)
{
    const QString on = muted ? QStringLiteral("1") : QStringLiteral("0");
    if (haveTool(QStringLiteral("wpctl"))
        && runQuiet(QStringLiteral("wpctl"),
                    {QStringLiteral("set-mute"), QStringLiteral("@DEFAULT_AUDIO_SINK@"), on}))
        return true;
    if (haveTool(QStringLiteral("pactl")))
        return runQuiet(QStringLiteral("pactl"),
                        {QStringLiteral("set-sink-mute"), QStringLiteral("@DEFAULT_SINK@"), on});
    return false;
}

TrayState SystemState::read()
{
    TrayState state;
    readNetwork(state);
    readVolume(state);
    return state;
}

} // namespace sakhr
