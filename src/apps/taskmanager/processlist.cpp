#include "processlist.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QThread>

#include <algorithm>

namespace sakhr {
namespace {

QString readFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll());
}

// /proc/<pid>/stat: the name sits in parentheses and may contain spaces, so the
// fields are counted from the closing bracket rather than split blindly.
bool parseStat(const QString &stat, QString *name, QString *state, qint64 *utime, qint64 *stime)
{
    const int open = stat.indexOf(QLatin1Char('('));
    const int close = stat.lastIndexOf(QLatin1Char(')'));
    if (open < 0 || close <= open)
        return false;
    *name = stat.mid(open + 1, close - open - 1);
    const QStringList rest = stat.mid(close + 2).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    // Field 3 in /proc's own numbering is the state, and the first one after the
    // name; utime and stime are fields 14 and 15, so 11 and 12 in this list.
    if (rest.size() < 13)
        return false;
    *state = rest.at(0);
    *utime = rest.at(11).toLongLong();
    *stime = rest.at(12).toLongLong();
    return true;
}

qint64 rssKb(const QString &status)
{
    const QStringList lines = status.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (line.startsWith(QLatin1String("VmRSS:"))) {
            const QStringList parts = line.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            if (parts.size() >= 2)
                return parts.at(1).toLongLong();
        }
    }
    return 0;
}

} // namespace

QVector<ProcessInfo> ProcessList::read()
{
    QVector<ProcessInfo> processes;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 hz = 100; // USER_HZ on every Linux this ships to
    const int cores = qMax(1, QThread::idealThreadCount());

    const QStringList entries = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    QHash<int, Ticks> fresh;

    for (const QString &entry : entries) {
        bool ok = false;
        const int pid = entry.toInt(&ok);
        if (!ok)
            continue;

        QString name;
        QString state;
        qint64 utime = 0;
        qint64 stime = 0;
        const QString stat = readFile(QStringLiteral("/proc/%1/stat").arg(pid));
        if (stat.isEmpty() || !parseStat(stat, &name, &state, &utime, &stime))
            continue;

        ProcessInfo info;
        info.pid = pid;
        info.name = name;
        info.state = state;
        info.rssKb = rssKb(readFile(QStringLiteral("/proc/%1/status").arg(pid)));

        const Ticks ticks{utime + stime, now};
        fresh.insert(pid, ticks);
        if (m_previous.contains(pid)) {
            const Ticks before = m_previous.value(pid);
            const qint64 deltaTicks = ticks.total - before.total;
            const qint64 deltaMs = ticks.at - before.at;
            if (deltaMs > 0 && deltaTicks >= 0) {
                const double seconds = deltaMs / 1000.0;
                info.cpuPercent = (double(deltaTicks) / hz) / seconds * 100.0 / cores;
            }
        }
        processes.append(info);
    }

    m_previous = fresh;

    std::sort(processes.begin(), processes.end(), [](const ProcessInfo &a, const ProcessInfo &b) {
        if (a.cpuPercent != b.cpuPercent)
            return a.cpuPercent > b.cpuPercent;
        if (a.rssKb != b.rssKb)
            return a.rssKb > b.rssKb;
        return a.pid < b.pid;
    });
    return processes;
}

} // namespace sakhr
