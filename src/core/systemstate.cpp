#include "core/systemstate.h"

#include <QDir>
#include <QFile>
#include <QProcess>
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

void readNetwork(TrayState &state)
{
    const QStringList names =
        QDir(QStringLiteral("/sys/class/net")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (names.isEmpty())
        return;
    state.knownNetwork = true;

    for (const QString &name : names) {
        if (name == QLatin1String("lo"))
            continue;
        const QString base = QStringLiteral("/sys/class/net/") + name;
        const QString operstate = readFile(base + QStringLiteral("/operstate"));
        if (operstate != QLatin1String("up") && operstate != QLatin1String("unknown"))
            continue;
        state.online = true;
        state.networkName = name;
        if (!QDir(base + QStringLiteral("/wireless")).exists())
            continue; // wired: no signal to report

        // /proc/net/wireless: "wlan0: 0000 65. -45. ..." - the second number is
        // the link quality out of 70.
        state.wifiBars = 1;
        for (const QString &line :
             readFile(QStringLiteral("/proc/net/wireless")).split(QLatin1Char('\n'))) {
            if (!line.startsWith(name + QLatin1Char(':')))
                continue;
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")),
                                                 Qt::SkipEmptyParts);
            if (parts.size() < 4)
                break;
            QString quality = parts.at(2);
            quality.remove(QLatin1Char('.'));
            bool ok = false;
            const int value = quality.toInt(&ok);
            if (!ok)
                break;
            state.wifiBars = value >= 70 ? 4 : value >= 55 ? 3 : value >= 35 ? 2 : 1;
        }
        break;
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

} // namespace

TrayState SystemState::read()
{
    TrayState state;
    readNetwork(state);
    readVolume(state);
    return state;
}

} // namespace sakhr
