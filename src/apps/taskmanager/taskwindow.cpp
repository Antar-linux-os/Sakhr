#include "taskwindow.h"

#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPen>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>

#include <signal.h>
#include <unistd.h>

#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kRowHeight = 30;
constexpr int kRefreshMs = 2000;

} // namespace

TaskWindow::TaskWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("إدارة المهام"));
    setLayoutDirection(Qt::RightToLeft);
    setMinimumSize(560, 420);
    resize(620, 460);

    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(14, 14, 14, 14);
    column->setSpacing(10);

    m_summary = new QLabel(this);
    m_summary->setFont(theme::arabicFont(12));
    m_summary->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    column->addWidget(m_summary);

    m_list = new QListWidget(this);
    m_list->setFont(theme::arabicFont(11.5));
    m_list->setLayoutDirection(Qt::RightToLeft);
    m_list->setAlternatingRowColors(true);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    column->addWidget(m_list, 1);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    auto *end = new QPushButton(QStringLiteral("إنهاء المهمة"), this);
    end->setFont(theme::arabicFont(11.5));
    end->setFixedHeight(32);
    connect(end, &QPushButton::clicked, this, &TaskWindow::endSelected);
    buttons->addWidget(end);
    buttons->addStretch(1);
    column->addLayout(buttons);

    m_timer = new QTimer(this);
    m_timer->setInterval(kRefreshMs);
    connect(m_timer, &QTimer::timeout, this, &TaskWindow::refresh);
    m_timer->start();

    refresh();
}

int TaskWindow::rowCount() const
{
    return m_list ? m_list->count() : 0;
}

void TaskWindow::refresh()
{
    const int selectedPid = m_list->currentItem() ? m_list->currentItem()->data(Qt::UserRole).toInt() : -1;
    m_rows = m_processes.read();

    m_list->clear();
    for (const ProcessInfo &process : m_rows) {
        // The name first, then what it costs: the same order the row reads in
        // every task manager a person has used, and the numbers are the ones the
        // decision needs.
        const QString text = QStringLiteral("%1   ·   %2   ·   %3 م.ب   ·   %4%")
                                 .arg(process.name)
                                 .arg(process.pid)
                                 .arg(process.rssKb / 1024)
                                 .arg(QString::number(process.cpuPercent, 'f', 1));
        auto *item = new QListWidgetItem(text, m_list);
        item->setData(Qt::UserRole, process.pid);
        item->setSizeHint(QSize(0, kRowHeight));
        if (process.pid == selectedPid)
            m_list->setCurrentItem(item);
    }

    m_summary->setText(QStringLiteral("%1 مهمة شغالة").arg(m_rows.size()));
}

void TaskWindow::endSelected()
{
    QListWidgetItem *item = m_list->currentItem();
    if (!item)
        return;
    const int pid = item->data(Qt::UserRole).toInt();
    if (pid <= 0 || pid == getpid())
        return;
    // A polite request first: the process gets to save and close. Anything that
    // needs more than that is a decision for the person, not for this window.
    if (::kill(pid, SIGTERM) != 0) {
        m_summary->setText(QStringLiteral("مش قادر أنهي %1").arg(pid));
        return;
    }
    m_summary->setText(QStringLiteral("طلبت إنهاء %1").arg(pid));
    refresh();
}

void TaskWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), theme::menuBg());
    painter.setPen(QPen(theme::menuBorder(), 1));
    painter.drawRect(rect().adjusted(0, 0, -1, -1));
}

} // namespace sakhr
