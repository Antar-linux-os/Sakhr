#include "panel/panel.h"

#include <QColor>
#include <QDate>
#include <QFont>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QTime>
#include <QTimer>

#include "core/assets.h"
#include "core/glyphs.h"
#include "core/settingsstore.h"
#include "core/theme.h"

namespace sakhr {
namespace {

// Token values, docs/design-tokens.md: panel-height 46, panel-padding 0 12,
// start-btn 44x34 r7, task-btn height 34 r6, clock 13/10.5, tray 15 gap 13.
constexpr int kPanelPadding = 12;
constexpr int kStartButtonWidth = 44;
constexpr int kStartButtonHeight = 34;
constexpr int kStartButtonRadius = 7;
constexpr int kTaskHeight = 34;
constexpr int kTaskRadius = 6;
constexpr int kTaskMaxWidth = 250;
constexpr int kStartZone = kStartButtonWidth + kPanelPadding;
constexpr int kQuickZone = 118;

} // namespace

Panel::Panel(SettingsStore *settings, QWidget *parent)
    : QWidget(parent)
    , m_settings(settings)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnBottomHint | Qt::BypassWindowManagerHint
                   | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setCursor(Qt::ArrowCursor);

    // panel-start-emblem: 26 x 26 inside the 44x34 start button.
    m_emblem = assets::emblemTinted(26, QColor(0xcd, 0xd1, 0xd6));

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clockTimer->start(20000);

    // Twice a second is enough for a task list to feel alive on a machine this
    // slow, and cheap enough not to show up in the measurement.
    m_windowTimer = new QTimer(this);
    connect(m_windowTimer, &QTimer::timeout, this, &Panel::refreshWindows);
    m_windowTimer->start(500);
    refreshWindows();
}

void Panel::refreshWindows()
{
    const QVector<WindowInfo> next = WindowList::windows();
    bool changed = next.size() != m_windows.size();
    if (!changed) {
        for (int i = 0; i < next.size(); ++i) {
            if (next.at(i).id != m_windows.at(i).id || next.at(i).active != m_windows.at(i).active
                || next.at(i).hidden != m_windows.at(i).hidden
                || next.at(i).title != m_windows.at(i).title) {
                changed = true;
                break;
            }
        }
    }
    if (!changed)
        return;
    m_windows = next;
    update();
}

QVector<QRectF> Panel::taskRects() const
{
    QVector<QRectF> rects;
    const int h = height();
    const int startLeft = width() - kPanelPadding - kStartButtonWidth;
    int right = startLeft - 6;
    for (int i = 0; i < m_windows.size(); ++i) {
        const int width = qBound(120, width() / 5, kTaskMaxWidth);
        if (right - width < kQuickZone + 140)
            break; // no room left before the tray and the clock
        rects.append(QRectF(right - width, (h - kTaskHeight) / 2.0, width, kTaskHeight));
        right -= width + 6;
    }
    return rects;
}

QString Panel::describe() const
{
    QStringList rects;
    for (const QRectF &rect : taskRects())
        rects.append(QStringLiteral("%1,%2").arg(int(rect.left())).arg(int(rect.width())));
    int active = -1;
    for (int i = 0; i < m_windows.size(); ++i) {
        if (m_windows.at(i).active)
            active = i;
    }
    return QStringLiteral("tasks=%1 active=%2 rects=%3")
        .arg(m_windows.size())
        .arg(active)
        .arg(rects.join(QLatin1Char(';')));
}

QSize Panel::sizeHint() const
{
    return QSize(1024, m_settings ? m_settings->panelHeight() : 46);
}

QString Panel::clockText() const
{
    const QTime now = QTime::currentTime();
    int hour = now.hour() % 12;
    if (hour == 0)
        hour = 12;
    const QString suffix = now.hour() >= 12 ? QStringLiteral("م") : QStringLiteral("ص");
    return QStringLiteral("%1:%2 %3")
        .arg(hour)
        .arg(now.minute(), 2, 10, QLatin1Char('0'))
        .arg(suffix);
}

QString Panel::dateText() const
{
    const QDate today = QDate::currentDate();
    static const QLocale arabic(QLocale::Arabic, QLocale::Egypt);
    QString day = arabic.dayName(today.dayOfWeek(), QLocale::LongFormat);
    QString month = arabic.monthName(today.month(), QLocale::LongFormat);
    if (day.isEmpty())
        day = QLocale(QLocale::English).dayName(today.dayOfWeek(), QLocale::LongFormat);
    if (month.isEmpty())
        month = QLocale(QLocale::English).monthName(today.month(), QLocale::LongFormat);
    return QStringLiteral("%1 %2 %3 %4").arg(day).arg(today.day()).arg(month).arg(today.year());
}

void Panel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const int w = width();
    const int h = height();

    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::withTransparency(theme::panelBg(), m_settings->transparencyPercent()));
    painter.drawRect(QRectF(0, 0, w, h));
    painter.setPen(QPen(theme::panelBorderTop(), 1));
    painter.drawLine(QPointF(0, 0.5), QPointF(w, 0.5));
    painter.setPen(Qt::NoPen);

    // Start button at the right end: 44 x 34, radius 7.
    const QRectF startRect(w - kPanelPadding - kStartButtonWidth, (h - kStartButtonHeight) / 2.0,
                           kStartButtonWidth, kStartButtonHeight);
    painter.setBrush(theme::startButtonBg());
    painter.setPen(QPen(theme::startButtonBorder(), 1));
    painter.drawRoundedRect(startRect, kStartButtonRadius, kStartButtonRadius);
    if (!m_emblem.isNull()) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(QRectF(startRect.center().x() - m_emblem.width() / 2.0,
                                  startRect.center().y() - m_emblem.height() / 2.0,
                                  m_emblem.width(), m_emblem.height()),
                           m_emblem, m_emblem.rect());
    } else {
        paintGlyph(painter, Glyph::Palm,
                   QRectF(startRect.center().x() - 10, startRect.center().y() - 10, 20, 20),
                   theme::pinnedIcon());
    }

    // One button per open window, left of the start button: height 34, radius 6.
    // The active one wears the start button's fill, so "which window am I in" is
    // answered by the same two greys the bar already uses.
    const QVector<QRectF> tasks = taskRects();
    for (int i = 0; i < tasks.size() && i < m_windows.size(); ++i) {
        const QRectF &taskRect = tasks.at(i);
        const WindowInfo &window = m_windows.at(i);
        painter.setPen(QPen(window.active ? theme::startButtonBorder() : theme::taskBorder(), 1));
        painter.setBrush(window.active ? theme::startButtonBg() : theme::taskBg());
        painter.drawRoundedRect(taskRect, kTaskRadius, kTaskRadius);
        paintGlyph(painter, Glyph::Terminal,
                   QRectF(taskRect.right() - 11 - 16, taskRect.center().y() - 8, 16, 16),
                   theme::taskIcon());
        painter.setPen(QPen(theme::taskLabel()));
        painter.setFont(theme::arabicFont(11.5));
        const QString label = painter.fontMetrics().elidedText(
            window.title, Qt::ElideRight, int(taskRect.width() - 11 - 11 - 16 - 6));
        painter.drawText(QRectF(taskRect.left() + 11, taskRect.top(),
                                taskRect.width() - 11 - 11 - 16 - 6, taskRect.height()),
                         Qt::AlignRight | Qt::AlignVCenter, label);
        painter.setPen(Qt::NoPen);
    }

    // Tray, right of the clock block: 15 px icons, 13 px apart.
    int trayX = kQuickZone + 10;
    for (Glyph glyph : {Glyph::Wifi, Glyph::Volume}) {
        paintGlyph(painter, glyph, QRectF(trayX, (h - 15) / 2.0, 15, 15), theme::trayIcon());
        trayX += 15 + 13;
    }

    // Clock and date at the far left: 13 and 10.5.
    painter.setLayoutDirection(Qt::LeftToRight);
    painter.setPen(QPen(theme::clockTime()));
    painter.setFont(theme::arabicFont(13));
    painter.drawText(QRectF(kPanelPadding, 5, 110, 18), Qt::AlignLeft | Qt::AlignVCenter, clockText());
    painter.setPen(QPen(theme::clockDate()));
    painter.setFont(theme::arabicFont(10.5));
    painter.drawText(QRectF(kPanelPadding, 23, 120, 15), Qt::AlignLeft | Qt::AlignVCenter, dateText());
    painter.setLayoutDirection(Qt::RightToLeft);
}

void Panel::mouseReleaseEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (pos.x() >= width() - kStartZone && pos.y() < height()) {
        emit startButtonClicked();
        return;
    }
    if (pos.x() <= kQuickZone) {
        emit quickSettingsRequested();
        return;
    }
    const QVector<QRectF> tasks = taskRects();
    for (int i = 0; i < tasks.size() && i < m_windows.size(); ++i) {
        if (!tasks.at(i).contains(pos))
            continue;
        const WindowInfo &window = m_windows.at(i);
        if (window.active)
            WindowList::minimise(window.id);
        else
            WindowList::activate(window.id);
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

} // namespace sakhr
