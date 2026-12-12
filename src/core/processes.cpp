#include "core/processes.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

#include <csignal>
#include <unistd.h>

namespace sakhr {
namespace processes {
namespace {

// /proc/<pid>/stat: the command name is in parentheses and may contain spaces
// and parentheses of its own, so everything after the last ')' is what is parsed
// by field position. Field 3 in the file is the state, 14 and 15 are utime and
// stime, 24 is rss in pages.
bool readStat(const QString &path, Process *process, qint64 *ticks, qint64 *rssPages)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray line = file.readAll();
    const int close = line.lastIndexOf(')');
    if (close < 0)
        return false;
    const QList<QByteArray> fields = line.mid(close + 2).simplified().split(' ');
    // fields[0] is the state: the third field of the file.
    if (fields.size() < 22)
        return false;
    process->state = QChar(fields.at(0).at(0));
    bool okU = false;
    bool okS = false;
    const qint64 utime = fields.at(11).toLongLong(&okU);
    const qint64 stime = fields.at(12).toLongLong(&okS);
    *ticks = (okU && okS) ? utime + stime : -1;
    bool okRss = false;
    const qint64 pages = fields.at(21).toLongLong(&okRss);
    *rssPages = okRss ? pages : -1;
    return true;
}

QString readComm(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    return QString::fromUtf8(file.readAll()).trimmed();
}

QString readCommandLine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return QString();
    QByteArray raw = file.readAll();
    for (char &byte : raw)
        if (byte == '\0' || byte == '\n' || byte == '\t')
            byte = ' ';
    return QString::fromUtf8(raw).trimmed();
}

// The owner is a fact or it is not. /proc/<pid> is owned by the process's uid, so
// that is the read; the name is a second read that may fail on its own.
void readOwner(const QString &dir, Process *process)
{
    const QFileInfo info(dir);
    const int uid = static_cast<int>(info.ownerId());
    if (uid < 0)
        return;
    process->ownerUid = uid;
}

} // namespace

Snapshot read(const QString &procRoot)
{
    Snapshot snapshot;
    QDir proc(procRoot);
    if (!proc.exists())
        return snapshot;

    QFile stat(proc.filePath(QStringLiteral("stat")));
    if (stat.open(QIODevice::ReadOnly)) {
        const QByteArray line = stat.readLine();
        const QList<QByteArray> fields = line.simplified().split(' ');
        // cpu  user nice system idle iowait irq softirq steal …
        if (!fields.isEmpty() && fields.at(0) == "cpu" && fields.size() > 4) {
            qint64 total = 0;
            bool ok = true;
            for (int i = 1; i < fields.size(); ++i) {
                bool fieldOk = false;
                const qint64 value = fields.at(i).toLongLong(&fieldOk);
                if (!fieldOk) {
                    ok = false;
                    break;
                }
                total += value;
            }
            snapshot.totalTicks = ok ? total : -1;
        }
    }
    snapshot.read = true;

    const long pageSize = ::sysconf(_SC_PAGESIZE);
    const QStringList entries = proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &entry : entries) {
        bool isPid = false;
        const int pid = entry.toInt(&isPid);
        if (!isPid || pid <= 0)
            continue;
        const QString dir = proc.filePath(entry);
        Process process;
        process.pid = pid;
        qint64 ticks = -1;
        qint64 rssPages = -1;
        if (!readStat(dir + QStringLiteral("/stat"), &process, &ticks, &rssPages))
            continue; // it exited between the listing and the read: not a row
        process.cpuTicks = ticks;
        if (rssPages >= 0 && pageSize > 0)
            process.rssBytes = rssPages * pageSize;
        process.name = readComm(dir + QStringLiteral("/comm"));
        process.command = readCommandLine(dir + QStringLiteral("/cmdline"));
        // The kernel cuts comm at 15 characters. When it is at that limit the
        // command's own first word is the name a person recognises.
        if ((process.name.size() >= 15 || process.name.isEmpty()) && !process.command.isEmpty())
            process.name = process.command.section(QLatin1Char(' '), 0, 0).section(QLatin1Char('/'), -1);
        readOwner(dir, &process);
        snapshot.processes.append(process);
    }
    return snapshot;
}

void applyCpuPercent(const Snapshot &earlier, Snapshot *later)
{
    if (!later || earlier.totalTicks < 0 || later->totalTicks < 0
        || later->totalTicks <= earlier.totalTicks) {
        return;
    }
    const qint64 totalDelta = later->totalTicks - earlier.totalTicks;
    for (Process &process : later->processes) {
        const Process *before = nullptr;
        for (const Process &candidate : earlier.processes) {
            if (candidate.pid == process.pid) {
                before = &candidate;
                break;
            }
        }
        // No earlier sample, or the counter went backwards: unknown, not zero.
        if (!before || before->cpuTicks < 0 || process.cpuTicks < 0
            || process.cpuTicks < before->cpuTicks)
            continue;
        const qint64 delta = process.cpuTicks - before->cpuTicks;
        process.cpuPercent = 100.0 * static_cast<double>(delta) / static_cast<double>(totalDelta);
    }
}

void sortBy(QVector<Process> *list, SortKey key, bool descending)
{
    if (!list)
        return;
    std::sort(list->begin(), list->end(), [key, descending](const Process &a, const Process &b) {
        // A known value always comes before an unknown one, whichever way the
        // column is pointing.
        const auto knownFirst = [](bool aKnown, bool bKnown, bool &handled) {
            handled = aKnown != bKnown;
            return aKnown;
        };
        bool handled = false;
        switch (key) {
        case SortKey::Memory: {
            const bool first = knownFirst(a.rssBytes >= 0, b.rssBytes >= 0, handled);
            if (handled)
                return first;
            if (a.rssBytes != b.rssBytes)
                return descending ? a.rssBytes > b.rssBytes : a.rssBytes < b.rssBytes;
            break;
        }
        case SortKey::Cpu: {
            const bool first = knownFirst(a.cpuPercent >= 0, b.cpuPercent >= 0, handled);
            if (handled)
                return first;
            if (a.cpuPercent != b.cpuPercent)
                return descending ? a.cpuPercent > b.cpuPercent : a.cpuPercent < b.cpuPercent;
            break;
        }
        case SortKey::Name: {
            // Case-insensitive, so a capital does not jump the queue: Xorg belongs
            // between quiet and the next name, not before busy.
            const int order = QString::compare(a.name, b.name, Qt::CaseInsensitive);
            if (order != 0)
                return descending ? order > 0 : order < 0;
            break;
        }
        case SortKey::Pid:
            if (a.pid != b.pid)
                return descending ? a.pid > b.pid : a.pid < b.pid;
            break;
        }
        return a.pid < b.pid;
    });
}

void sortForDisplay(QVector<Process> *list)
{
    if (!list)
        return;
    std::sort(list->begin(), list->end(), [](const Process &a, const Process &b) {
        const bool aKnown = a.cpuPercent >= 0;
        const bool bKnown = b.cpuPercent >= 0;
        if (aKnown != bKnown)
            return aKnown; // unknowns last
        if (aKnown && bKnown && a.cpuPercent != b.cpuPercent)
            return a.cpuPercent > b.cpuPercent;
        const bool aMemory = a.rssBytes >= 0;
        const bool bMemory = b.rssBytes >= 0;
        if (aMemory != bMemory)
            return aMemory;
        if (aMemory && bMemory && a.rssBytes != b.rssBytes)
            return a.rssBytes > b.rssBytes;
        return a.pid < b.pid;
    });
}

namespace {

// A process that has stopped but has not been reaped yet is a zombie: /proc still
// has a directory for it, but it is not running anything. Treating a zombie as
// "still running" makes a kill look like it failed when it worked.
bool stillRunning(int pid)
{
    QFile stat(QStringLiteral("/proc/%1/stat").arg(pid));
    if (!stat.open(QIODevice::ReadOnly))
        return false;
    const QByteArray line = stat.readAll();
    const int close = line.lastIndexOf(')');
    if (close < 0 || close + 2 >= line.size())
        return true;
    const char state = line.at(close + 2);
    return state != 'Z' && state != 'X';
}

} // namespace

EndResult endProcess(int pid, const QString &name)
{
    EndResult result;
    result.found = stillRunning(pid);
    if (!result.found) {
        result.words = QStringLiteral("العملية %1 مش موجودة، يبدو إنها خلصت لوحدها.").arg(name);
        return result;
    }
    if (pid <= 1) {
        result.words = QStringLiteral("مش هنهي %1: دي عملية النظام الأولى.").arg(name);
        return result;
    }

    ::kill(pid, SIGTERM);
    // A process that is going down usually needs a moment; 300ms is enough for the
    // ones that are listening and cheap for the ones that are not.
    for (int i = 0; i < 30; ++i) {
        if (!stillRunning(pid)) {
            result.ended = true;
            result.words = QStringLiteral("خلصت %1.").arg(name);
            return result;
        }
        ::usleep(10000);
    }
    ::kill(pid, SIGKILL);
    for (int i = 0; i < 30; ++i) {
        if (!stillRunning(pid)) {
            result.ended = true;
            result.forced = true;
            // The claim is what happened, not why: it did not stop within the time
            // it was given, so the force was used. A rig where SIGTERM never lands
            // would otherwise make this sentence say something it cannot know.
            result.words = QStringLiteral("%1 مقفتش في الوقت اللي أديتها، فاتنهتت بالقوة.")
                               .arg(name);
            return result;
        }
        ::usleep(10000);
    }
    result.words = QStringLiteral("%1 لسه شغالة. غالباً مالكها مش إنت، أو واقفة في حاجة مش بتسيبها.")
                       .arg(name);
    return result;
}

} // namespace processes
} // namespace sakhr
