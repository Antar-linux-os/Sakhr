#pragma once

#include <QHash>
#include <QString>
#include <QVector>

namespace sakhr {

// One process, as /proc describes it right now.
struct ProcessInfo
{
    int pid = 0;
    QString name;
    QString state;      // R, S, D, Z ... as /proc/<pid>/stat writes it
    qint64 rssKb = 0;   // resident pages, in kilobytes
    double cpuPercent = 0.0; // since the previous reading, over all cores
};

// The machine's processes, read from /proc. `previousTicks` carries the CPU
// counters from the last call so a percentage is a delta and not a lifetime
// average: the question is "what is heavy now", not "what has run a lot".
class ProcessList
{
public:
    QVector<ProcessInfo> read();

private:
    struct Ticks
    {
        qint64 total = 0;
        qint64 at = 0; // monotonic milliseconds when it was read
    };
    QHash<int, Ticks> m_previous;
};

} // namespace sakhr
