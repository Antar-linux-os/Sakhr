#pragma once

#include <QString>
#include <QVector>

namespace sakhr {

// The machine's processes, read from /proc and from nothing else.
//
// A task manager is judged on whether it tells the truth about the machine, so
// every field here is either read or explicitly unknown. There is no zero for
// "could not read it": memory that /proc will not give is -1, and a process that
// vanished between two reads is gone rather than shown as idle.
namespace processes {

struct Process
{
    int pid = 0;
    QString name;    // the kernel's short name, /proc/<pid>/comm
    QString command; // the command line, empty for kernel threads
    qint64 rssBytes = -1; // -1: the machine did not say
    double cpuPercent = -1; // -1: no second sample to compare with yet
    qint64 cpuTicks = -1;   // utime + stime, the raw number the percentage comes from
    QChar state;            // R, S, D, Z, T … as /proc/<pid>/stat spells it
    int ownerUid = -1;
    QString ownerName;      // empty when the uid has no name we can read
};

// One reading of the machine. `totalTicks` is the machine's own cpu total at the
// same moment, which is what a percentage is a fraction of.
struct Snapshot
{
    QVector<Process> processes;
    qint64 totalTicks = -1; // -1: /proc/stat did not answer
    bool read = false;      // false: /proc itself could not be read
};

// `procRoot` exists so the checks can drive a fixture instead of the real machine.
Snapshot read(const QString &procRoot = QStringLiteral("/proc"));

// CPU share between two snapshots of the same machine. A process in `later` that
// was not in `earlier` has no previous number, so its share stays -1 rather than
// being counted from zero and shown as a spike.
void applyCpuPercent(const Snapshot &earlier, Snapshot *later);

// Sorted the way a person looks at a busy machine: what is using the processor,
// then what is using the memory. Unknowns sort last, not first.
// What the list can be ordered by. A value the machine did not give is never
// claimed to be the smallest or the largest: it sorts last in both directions.
enum class SortKey { Cpu, Memory, Name, Pid };

void sortBy(QVector<Process> *list, SortKey key, bool descending);

// The order a person opens a task manager for: the busiest first.
void sortForDisplay(QVector<Process> *list);

// SIGTERM, then wait briefly, then SIGKILL if it is still there. Returns what
// happened, in words, because "killed" and "would not die" are different facts.
struct EndResult
{
    bool found = false;
    bool ended = false;
    bool forced = false;   // SIGKILL was needed
    QString words;         // the sentence the window shows
};

EndResult endProcess(int pid, const QString &name);

} // namespace processes
} // namespace sakhr
