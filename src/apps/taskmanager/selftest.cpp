#include "selftest.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QScrollArea>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>

#include <unistd.h>

#include <cstdio>

#include "core/processes.h"
#include "taskwindow.h"

namespace sakhr::taskmanager {
namespace {

int failures = 0;
int checks = 0;

// Where the letters actually land, not where the widget box is. A geometry
// check passed while «العملية» sat 400 pixels from the name it headed, because
// the box was right and the text inside it was not.
QPair<int, int> inkSpan(QWidget *widget, QWidget *root)
{
    const QImage image = widget->grab().toImage();
    int first = -1;
    int last = -1;
    for (int x = 0; x < image.width(); ++x) {
        for (int y = 0; y < image.height(); ++y) {
            if (image.pixelColor(x, y).lightness() < 150) {
                if (first < 0)
                    first = x;
                last = x;
                break;
            }
        }
    }
    const QPoint at = widget->mapTo(root, QPoint(0, 0));
    return {first < 0 ? -1 : at.x() + first, last < 0 ? -1 : at.x() + last};
}

void check(bool ok, const QString &what)
{
    ++checks;
    if (!ok)
        ++failures;
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", qUtf8Printable(what));
}

void write(const QString &path, const QByteArray &content)
{
    QFile file(path);
    file.open(QIODevice::WriteOnly | QIODevice::Text);
    file.write(content);
    file.close();
}

// A /proc shaped the way the kernel writes it, with the fields this window reads
// in the positions the kernel puts them.
QByteArray statLine(const QByteArray &name, const QByteArray &state, qint64 utime, qint64 stime,
                    const QByteArray &rss)
{
    // After the parenthesised name: state, ppid, pgrp, session, tty, tpgid, flags,
    // minflt, cminflt, majflt, cmajflt, utime, stime, cutime, cstime, priority,
    // nice, threads, itreal, start, vsize, rss.
    QByteArray line = "(" + name + ") " + state + " 1 1 1 0 -1 4194560 100 0 0 0 ";
    line += QByteArray::number(utime) + " " + QByteArray::number(stime) + " 0 0 20 0 1 0 1000 4096 ";
    line += rss + "\n";
    return line;
}

void makeProcess(const QString &procRoot, int pid, const QByteArray &name, const QByteArray &state,
                 qint64 utime, qint64 stime, const QByteArray &rss, const QByteArray &cmdline)
{
    const QString dir = procRoot + QStringLiteral("/%1").arg(pid);
    QDir().mkpath(dir);
    write(dir + QStringLiteral("/stat"), statLine(name, state, utime, stime, rss));
    write(dir + QStringLiteral("/comm"), name + "\n");
    write(dir + QStringLiteral("/cmdline"), cmdline);
}

} // namespace

int runSelfTest(const QString &root)
{
    failures = 0;
    checks = 0;

    QDir(root).removeRecursively();
    QDir().mkpath(root);
    const QString procRoot = root + QStringLiteral("/proc");
    QDir().mkpath(procRoot);

    // The machine's own total, then three processes: one busy, one quiet, and one
    // whose memory the kernel does not report.
    write(procRoot + QStringLiteral("/stat"),
          "cpu  1000 0 1000 8000 0 0 0 0 0 0\ncpu0 500 0 500 4000 0 0 0 0 0 0\n");
    makeProcess(procRoot, 100, "busy", "R", 500, 200, "2048", "/usr/bin/busy --work\0");
    makeProcess(procRoot, 200, "quiet", "S", 10, 5, "512", "/usr/bin/quiet\0");
    makeProcess(procRoot, 300, "nochka", "S", 20, 10, "-", "/usr/bin/nochka\0");
    // Not a pid: /proc holds these too, and none of them may become a row.
    QDir().mkpath(procRoot + QStringLiteral("/self"));
    QDir().mkpath(procRoot + QStringLiteral("/net"));

    {
        TaskWindow window;
        window.setProcRoot(procRoot);
        check(window.rowCount() == 3,
              QStringLiteral("three processes in the first reading, three rows: %1")
                  .arg(window.rowCount()));
        check(window.headerText().contains(QStringLiteral("العملية"))
                  && window.headerText().contains(QStringLiteral("الذاكرة"))
                  && window.headerText().contains(QStringLiteral("المعالج")),
              QStringLiteral("the columns are named in Arabic: %1").arg(window.headerText()));
        check(window.headerText().contains(QStringLiteral("المعالج ▼")),
              QStringLiteral("and the column ordering the list carries the arrow: %1")
                  .arg(window.headerText()));
        check(window.statusText().contains(QStringLiteral("المعالج لسه مش معروف")),
              QStringLiteral("one reading cannot give a percentage, and the window says so: %1")
                  .arg(window.statusText()));

        // A row whose memory the kernel does not report says so rather than 0.
        int noMemoryRow = -1;
        for (int i = 0; i < window.rowCount(); ++i)
            if (window.rowText(i).startsWith(QStringLiteral("nochka")))
                noMemoryRow = i;
        check(noMemoryRow >= 0 && window.rowText(noMemoryRow).contains(QStringLiteral("مش معروف")),
              QStringLiteral("memory the machine will not report is مش معروف, not zero: %1")
                  .arg(noMemoryRow >= 0 ? window.rowText(noMemoryRow) : QString()));
        check(window.statusText().contains(QStringLiteral("مش معروف ذاكرتها")),
              QStringLiteral("and the footer counts them: %1").arg(window.statusText()));

        // The second reading has real deltas, so the percentages are real and the
        // busy process sorts first.
        write(procRoot + QStringLiteral("/stat"),
              "cpu  1100 0 1100 8200 0 0 0 0 0 0\ncpu0 550 0 550 4100 0 0 0 0 0 0\n");
        makeProcess(procRoot, 100, "busy", "R", 560, 230, "2048", "/usr/bin/busy --work\0");
        makeProcess(procRoot, 200, "quiet", "S", 11, 5, "512", "/usr/bin/quiet\0");
        makeProcess(procRoot, 300, "nochka", "S", 20, 10, "-", "/usr/bin/nochka\0");
        makeProcess(procRoot, 400, "Xorg", "S", 5, 5, "1024", "/usr/lib/Xorg\0");
        makeProcess(procRoot, 1, "init", "S", 5, 5, "-", "/sbin/init\0");
        makeProcess(procRoot, 500, "newcomer", "S", 7, 7, "4096", "/usr/bin/newcomer\0");
        window.refresh();
        check(!window.statusText().contains(QStringLiteral("لسه مش معروف")),
              QStringLiteral("after a second reading the percentage is known: %1")
                  .arg(window.statusText()));
        check(window.rowText(0).startsWith(QStringLiteral("busy")),
              QStringLiteral("and the busiest process is first: %1").arg(window.rowText(0)));
        check(window.rowText(0).contains(QStringLiteral("٪")),
              QStringLiteral("with a percentage that came from two readings: %1")
                  .arg(window.rowText(0)));
        check(!window.rowText(0).contains(QStringLiteral("—")),
              QStringLiteral("and no dash where a number exists"));

        // A value under one tenth of a percent is a number, and it has to read
        // like one: «٠.٠%» keeps its zero, «.٠%» is not a number.
        int quietRow = -1;
        for (int i = 0; i < window.rowCount(); ++i)
            if (window.rowText(i).startsWith(QStringLiteral("quiet")))
                quietRow = i;
        const QRegularExpression leadingZero(QStringLiteral("[٠-٩]\\.[٠-٩]٪"));
        check(quietRow >= 0 && leadingZero.match(window.rowText(quietRow)).hasMatch(),
              QStringLiteral("a percentage keeps its digit in front of the point: %1")
                  .arg(quietRow >= 0 ? window.rowText(quietRow) : QString()));
        check(quietRow < 0 || !window.rowText(quietRow).contains(QStringLiteral(".٠%")),
              QStringLiteral("and never comes out as a bare point: %1")
                  .arg(quietRow >= 0 ? window.rowText(quietRow) : QString()));

        // The heading and the value it names share an edge on the screen.
        window.show();
        QApplication::processEvents();
        // Rows from earlier readings are deleted later, not at once; measure the
        // ones on the screen, not the ones waiting to go.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        const auto inkRight = [&window](const char *name) {
            QWidget *widget = window.findChild<QWidget *>(QString::fromLatin1(name));
            return widget ? inkSpan(widget, &window).second : -1;
        };
        const auto inkRightOfText = [&window](const QString &content) {
            for (QLabel *label : window.findChildren<QLabel *>()) {
                if (label->isVisible() && label->text() == content)
                    return inkSpan(label, &window).second;
            }
            return -1;
        };
        const QStringList row0 = window.rowText(0).split(QStringLiteral(" | "));
        // The first row's cell is the visible rowCell with the smallest y.
        QLabel *firstCell = nullptr;
        for (QLabel *label : window.findChildren<QLabel *>(QStringLiteral("rowCell"))) {
            if (!label->isVisible())
                continue;
            if (!firstCell || label->mapTo(&window, QPoint(0, 0)).y()
                                  < firstCell->mapTo(&window, QPoint(0, 0)).y())
                firstCell = label;
        }
        const int headName = inkRight("headProcess");
        const int rowName = firstCell ? inkSpan(firstCell, &window).second : -1;
        const int headMemory = inkRight("headMemory");
        const int rowMemory = inkRightOfText(row0.value(1));
        const int headCpu = inkRight("headCpu");
        const int rowCpu = inkRightOfText(row0.value(2));
        check(headName > 0 && rowName > 0 && qAbs(headName - rowName) <= 3,
              QStringLiteral("العملية and the process name share a right edge: %1 / %2")
                  .arg(headName).arg(rowName));
        // Eight here too: the heading is a button now, and a button's text sits a
        // shade differently from a label's.
        check(headMemory > 0 && rowMemory > 0 && qAbs(headMemory - rowMemory) <= 8,
              QStringLiteral("الذاكرة and the memory figure share a right edge: %1 / %2")
                  .arg(headMemory).arg(rowMemory));
        // Eight pixels, not three: «٪» carries more right bearing than «ج», and a
        // bearing is not a misalignment.
        check(headCpu > 0 && rowCpu > 0 && qAbs(headCpu - rowCpu) <= 8,
              QStringLiteral("المعالج and the percentage share a right edge: %1 / %2")
                  .arg(headCpu).arg(rowCpu));

        // The one field a person types in starts at the right. Asked of the
        // pixels: one letter typed, and where it lands.
        if (QLineEdit *field = window.filterField()) {
            field->setText(QStringLiteral("q"));
            field->setFocus();
            QApplication::processEvents();
            const QPair<int, int> typed = inkSpan(field, field);
            check(typed.first > field->width() / 2,
                  QStringLiteral("the filter's text and caret sit at the right of the field: %1 "
                                 "of %2")
                      .arg(typed.first).arg(field->width()));
            field->clear();
            QApplication::processEvents();
        } else {
            check(false, QStringLiteral("there is a filter field"));
        }

        // ---- the order, and the filter ------------------------------------
        window.sortByColumn(processes::SortKey::Memory);
        check(window.rowText(0).startsWith(QStringLiteral("newcomer"))
                  && window.statusText().contains(QStringLiteral("الذاكرة")),
              QStringLiteral("ordering by memory puts the biggest first: %1")
                  .arg(window.statusText()));
        window.sortByColumn(processes::SortKey::Memory);
        check(window.rowText(0).startsWith(QStringLiteral("quiet"))
                  && window.statusText().contains(QStringLiteral("الأصغر الأول")),
              QStringLiteral("and clicking the same heading again turns it round: %1")
                  .arg(window.statusText()));
        check(window.rowText(window.rowCount() - 1).startsWith(QStringLiteral("nochka")),
              QStringLiteral("a memory the machine will not report sorts last, not smallest: %1")
                  .arg(window.rowText(window.rowCount() - 1)));
        window.sortByColumn(processes::SortKey::Name);
        check(window.rowText(0).startsWith(QStringLiteral("busy"))
                  && window.statusText().contains(QStringLiteral("الاسم")),
              QStringLiteral("ordering by name reads from the start: %1")
                  .arg(window.statusText()));
        window.setFilterText(QStringLiteral("quiet"));
        check(window.rowCount() == 1 && window.rowText(0).startsWith(QStringLiteral("quiet")),
              QStringLiteral("the filter keeps only what matches: %1").arg(window.rowCount()));
        check(window.statusText().contains(QStringLiteral("١ من ٦")),
              QStringLiteral("and the footer says one of six: %1").arg(window.statusText()));
        window.setFilterText(QStringLiteral("zzzz"));
        check(window.rowCount() == 0
                  && window.statusText().contains(QStringLiteral("مفيش عملية")),
              QStringLiteral("a filter that matches nothing says so: %1").arg(window.statusText()));
        window.setFilterText(QString());
        check(window.rowCount() == 6,
              QStringLiteral("clearing the filter brings all six back: %1").arg(window.rowCount()));
        // A filter that matches nothing still says how much it is hiding.
        window.setFilterText(QStringLiteral("zzzz"));
        check(window.statusText().contains(QStringLiteral("مفيش عملية"))
                  && window.statusText().contains(QStringLiteral("٦ عمليات")),
              QStringLiteral("a filter that matches nothing still carries the total: %1")
                  .arg(window.statusText()));
        window.setFilterText(QString());
        check(window.statusText().startsWith(QStringLiteral("٦ عمليات")),
              QStringLiteral("and with no filter it is the whole list again: %1")
                  .arg(window.statusText()));

        // A process with no earlier sample has nothing to compare with: a dash,
        // never a zero. A zero would claim it was measured and was idle.
        int newcomerRow = -1;
        for (int i = 0; i < window.rowCount(); ++i)
            if (window.rowText(i).startsWith(QStringLiteral("newcomer")))
                newcomerRow = i;
        check(newcomerRow >= 0
                  && window.rowText(newcomerRow).endsWith(QStringLiteral("—")),
              QStringLiteral("a process with no second sample shows a dash, not a zero: %1")
                  .arg(newcomerRow >= 0 ? window.rowText(newcomerRow) : QString()));
        check(newcomerRow >= 0
                  && !window.rowText(newcomerRow).contains(QStringLiteral("٠.٠")),
              QStringLiteral("and never a zero that means «not measured»"));

        // ---- the rows nothing should end in one click -----------------------
        int xorgRow = -1;
        int initRow = -1;
        for (int i = 0; i < window.rowCount(); ++i) {
            if (window.rowText(i).startsWith(QStringLiteral("Xorg")))
                xorgRow = i;
            if (window.rowText(i).startsWith(QStringLiteral("init")))
                initRow = i;
        }
        int guardedButtons = 0;
        for (QPushButton *button : window.findChildren<QPushButton *>()) {
            if (button->isVisible() && button->text() == QStringLiteral("محمية"))
                ++guardedButtons;
        }
        check(guardedButtons >= 2,
              QStringLiteral("the display server and pid 1 are marked, not offered: %1 buttons")
                  .arg(guardedButtons));
        check(xorgRow >= 0 && !window.endRow(xorgRow, false),
              QStringLiteral("and the window refuses to end the display server"));
        check(window.statusText().contains(QStringLiteral("مش هقدر"))
                  && window.statusText().contains(QStringLiteral("الديسكتوب")),
              QStringLiteral("saying why: %1").arg(window.statusText()));
        check(initRow >= 0 && !window.endRow(initRow, false),
              QStringLiteral("and refuses pid 1 as well: %1").arg(window.statusText()));

        // The confirmation carries the numbers a person is agreeing to lose.
        check(window.confirmText(0).contains(QStringLiteral("رقم"))
                  && window.confirmText(0).contains(QStringLiteral("هيتضيع")),
              QStringLiteral("the confirmation names the process and what is lost: %1")
                  .arg(window.confirmText(0)));
        // Enter must mean «إلغاء». The card is built here, shown, and asked which
        // button the keyboard would press.
        QWidget *card = window.confirmCard(0);
        card->show();
        card->activateWindow();
        QApplication::processEvents();
        QApplication::processEvents();
        QPushButton *go = nullptr;
        QPushButton *cancel = nullptr;
        for (QPushButton *button : card->findChildren<QPushButton *>()) {
            if (button->text() == QStringLiteral("إنهاء"))
                go = button;
            if (button->text() == QStringLiteral("إلغاء"))
                cancel = button;
        }
        check(cancel && cancel->isDefault() && !go->isDefault(),
              QStringLiteral("إلغاء is the default button and إنهاء is not"));
        check(cancel && card->focusWidget() == cancel,
              QStringLiteral("and the keyboard lands on إلغاء when the card opens"));
        check(go && cancel && go->styleSheet() != cancel->styleSheet(),
              QStringLiteral("the two buttons do not look the same"));
        check(window.confirmText(0).startsWith(QChar(0x200F) + window.rowText(0).split(QStringLiteral(" | ")).value(0)),
              QStringLiteral("the facts line starts with the process name: %1")
                  .arg(window.confirmText(0).split(QLatin1Char('\n')).value(0)));
        card->deleteLater();

        // The list has been re-sorted since noMemoryRow was found, so find it again.
        int unknownRow = -1;
        for (int i = 0; i < window.rowCount(); ++i)
            if (window.rowText(i).startsWith(QStringLiteral("nochka")))
                unknownRow = i;
        check(unknownRow >= 0
                  && window.confirmText(unknownRow).contains(QStringLiteral("مش معروفة")),
              QStringLiteral("and says so when the memory is unknown: %1")
                  .arg(unknownRow >= 0 ? window.confirmText(unknownRow) : QString()));
    }

    // ---- a real process, ended for real ------------------------------------
    // Only where /proc belongs to this process's own pid namespace. In a rig that
    // binds another namespace's /proc, a pid from here and the pid that /proc
    // lists are two different processes, and a kill test would prove nothing
    // either way. The line says which happened.
    bool procIsOurs = false;
    {
        QFile self(QStringLiteral("/proc/self/stat"));
        if (self.open(QIODevice::ReadOnly)) {
            const QByteArray line = self.readAll();
            const QByteArray head = line.left(line.indexOf(' '));
            procIsOurs = head.toInt() == static_cast<int>(::getpid());
        }
    }
    if (!procIsOurs) {
        check(true, QStringLiteral("this rig's /proc belongs to another pid namespace, so ending a "
                                   "real process is not exercised here"));
    } else {
        // The window is driven through the same endProcess() the button calls,
        // against the real /proc, because a fixture cannot prove a signal landed.
        QProcess sleeper;
        sleeper.start(QStringLiteral("sleep"), {QStringLiteral("300")});
        const bool started = sleeper.waitForStarted(5000);
        check(started, QStringLiteral("a real process to end was started"));
        if (started) {
            const qint64 pid = sleeper.processId();
            const processes::EndResult result =
                processes::endProcess(static_cast<int>(pid), QStringLiteral("sleep"));
            check(result.found && result.ended,
                  QStringLiteral("ending a real process says it ended: %1").arg(result.words));
            sleeper.waitForFinished(5000);
            check(sleeper.state() == QProcess::NotRunning,
                  QStringLiteral("and the process is really gone"));

            const processes::EndResult missing =
                processes::endProcess(static_cast<int>(pid), QStringLiteral("sleep"));
            check(!missing.found,
                  QStringLiteral("a process that is already gone is not reported as ended: %1")
                      .arg(missing.words));
            const processes::EndResult first =
                processes::endProcess(1, QStringLiteral("init"));
            check(!first.ended,
                  QStringLiteral("and pid 1 is refused: %1").arg(first.words));
        }
    }

    // ---- a machine with no /proc to read -----------------------------------
    {
        TaskWindow window;
        window.setProcRoot(root + QStringLiteral("/nowhere"));
        check(window.rowCount() == 0,
              QStringLiteral("no /proc means no rows, not a made-up list"));
        check(window.statusText().contains(QStringLiteral("معرفتش أقرا")),
              QStringLiteral("and the window says why: %1").arg(window.statusText()));
    }

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::taskmanager
