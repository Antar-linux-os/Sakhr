#include "panel/calendar.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPropertyAnimation>

#include "core/hijricalendar.h"
#include "core/theme.h"

namespace sakhr {
namespace {

// No token covers a calendar: the mockup has no such surface. These values are
// the panel's own metrics (cell 30, header 34) kept so the popup reads as part
// of the same strip; the colours are the start menu's, already in the tokens.
constexpr int kCellWidth = 30;
constexpr int kCellHeight = 26;
constexpr int kPadding = 12;
constexpr int kHeaderHeight = 30;
constexpr int kHijriHeight = 18;
constexpr int kWeekdayHeight = 20;
constexpr int kDateLineHeight = 26;
constexpr int kRows = 6;
constexpr int kColumns = 7;
constexpr int kArrowWidth = 24;
constexpr int kEffectsDurationMs = 160;

constexpr int popupWidth() { return kColumns * kCellWidth + 2 * kPadding; }
constexpr int popupHeight()
{
    return kPadding + kHeaderHeight + kHijriHeight + kWeekdayHeight + kRows * kCellHeight
        + kDateLineHeight + kPadding;
}

} // namespace

CalendarPopup::CalendarPopup(QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_shown(QDate::currentDate().addDays(1 - QDate::currentDate().day()))
    , m_selected(QDate::currentDate())
    , m_locale(QLocale::Arabic, QLocale::Egypt)

{
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setFixedSize(popupWidth(), popupHeight());
    setFocusPolicy(Qt::StrongFocus);
}

void CalendarPopup::popUp(const QRect &panelGeometry, bool animated)
{
    const QDate today = QDate::currentDate();
    m_shown = QDate(today.year(), today.month(), 1);
    m_selected = today;
    update();

    // Above the clock, at the panel's left edge.
    const int x = panelGeometry.left() + kPadding;
    const int y = panelGeometry.top() - height() - 6;
    move(x, y);

    setWindowOpacity(animated ? 0.0 : 1.0);
    show();
    setFocus(Qt::PopupFocusReason);
    if (animated) {
        auto *fade = new QPropertyAnimation(this, "windowOpacity", this);
        fade->setDuration(kEffectsDurationMs);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void CalendarPopup::setCaptureMode(bool on)
{
    if (on)
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
}

QString CalendarPopup::describe() const
{
    // The Hijri month the header line names, as numbers, so the probe can hold
    // it against what the shell says the selected day's Hijri date is. The line
    // and the footer must never disagree about the same day.
    const HijriDate hijri = hijriDate(m_selected);
    return QStringLiteral("%1-%2 day=%3 hijri-month=%4 hijri-year=%5")
        .arg(m_shown.year())
        .arg(m_shown.month())
        .arg(m_selected.toString(Qt::ISODate))
        .arg(hijri.valid ? hijri.month : -1)
        .arg(hijri.valid ? hijri.year : -1);
}

QRectF CalendarPopup::previousRect() const
{
    // Arabic reads right to left, so the earlier month is the right-hand arrow.
    return QRectF(width() - kPadding - kArrowWidth, kPadding, kArrowWidth, kHeaderHeight);
}

QRectF CalendarPopup::nextRect() const
{
    return QRectF(kPadding, kPadding, kArrowWidth, kHeaderHeight);
}

QRectF CalendarPopup::dayRect(const QDate &date) const
{
    const QDate first(m_shown.year(), m_shown.month(), 1);
    const int firstDay = int(m_locale.firstDayOfWeek());
    const int offset = (first.dayOfWeek() - firstDay + 7) % 7;
    const int index = offset + date.day() - 1;
    const qreal gridTop = kPadding + kHeaderHeight + kHijriHeight + kWeekdayHeight;
    return QRectF(kPadding + (index % kColumns) * kCellWidth,
                  gridTop + (index / kColumns) * kCellHeight, kCellWidth, kCellHeight);
}

void CalendarPopup::stepMonth(int months)
{
    m_shown = m_shown.addMonths(months);
    // The selection follows the month being looked at, so Enter always means
    // something visible.
    const QDate today = QDate::currentDate();
    if (m_shown.year() == today.year() && m_shown.month() == today.month()) {
        m_selected = today;
    } else {
        m_selected = QDate(m_shown.year(), m_shown.month(), qMin(m_selected.day(), m_shown.daysInMonth()));
    }
    update();
}

void CalendarPopup::select(const QDate &date)
{
    m_selected = date;
    if (date.month() != m_shown.month() || date.year() != m_shown.year())
        m_shown = QDate(date.year(), date.month(), 1);
    update();
}

QString CalendarPopup::hijriText(const QDate &date) const
{
    const HijriDate hijri = hijriDate(date);
    if (!hijri.valid)
        return QString();
    return QStringLiteral("%1 %2").arg(hijriMonthName(hijri.month)).arg(hijri.year);
}

QString CalendarPopup::fullDateText() const
{
    const QString gregorian = m_locale.toString(m_selected, QLocale::LongFormat);
    const HijriDate hijri = hijriDate(m_selected);
    if (!hijri.valid)
        return gregorian;
    return QStringLiteral("%1 · %2 %3 هـ").arg(gregorian, m_locale.toString(hijri.day),
                                               hijriText(m_selected));
}

void CalendarPopup::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(QPen(theme::menuBorder(), 1));
    painter.setBrush(theme::menuBg());
    painter.drawRoundedRect(QRectF(0.5, 0.5, width() - 1, height() - 1), 8, 8);

    // Header: the Gregorian month and year, the Hijri month under it, and the
    // two arrows at the sides.
    painter.setPen(QPen(theme::menuName()));
    painter.setFont(theme::arabicFont(12, QFont::DemiBold));
    const QString title = QStringLiteral("%1 %2")
                              .arg(m_locale.monthName(m_shown.month(), QLocale::LongFormat))
                              .arg(m_locale.toString(m_shown.year()));
    painter.drawText(QRectF(kPadding + kArrowWidth, kPadding,
                            width() - 2 * (kPadding + kArrowWidth), kHeaderHeight),
                     Qt::AlignCenter, title);

    painter.setFont(theme::arabicFont(10));
    painter.setPen(QPen(theme::clockDate()));
    // The Hijri month of the day wearing the marker, not of the first of the
    // Gregorian month: December 2026 begins in Jumada II and ends in Rajab, and
    // a header naming one while the footer names the other reads as a bug
    // because it is one.
    const QString hijri = hijriText(m_selected);
    if (!hijri.isEmpty()) {
        painter.drawText(QRectF(kPadding, kPadding + kHeaderHeight,
                                width() - 2 * kPadding, kHijriHeight),
                         Qt::AlignCenter, QStringLiteral("%1 هـ").arg(hijri));
    }

    painter.setFont(theme::arabicFont(13));
    painter.setPen(QPen(theme::rowChevron()));
    painter.drawText(previousRect(), Qt::AlignCenter, QStringLiteral("‹"));
    painter.drawText(nextRect(), Qt::AlignCenter, QStringLiteral("›"));

    // Weekday names, in the locale's own order: Egypt's week starts on Saturday.
    const int firstDay = int(m_locale.firstDayOfWeek());
    const qreal gridTop = kPadding + kHeaderHeight + kHijriHeight;
    painter.setFont(theme::arabicFont(9.5));
    painter.setPen(QPen(theme::clockDate()));
    for (int column = 0; column < kColumns; ++column) {
        const int weekday = ((firstDay - 1 + column) % 7) + 1;
        const QRectF cell(kPadding + column * kCellWidth, gridTop, kCellWidth, kWeekdayHeight);
        painter.drawText(cell, Qt::AlignCenter, m_locale.dayName(weekday, QLocale::ShortFormat));
    }

    // The days. Cells are laid out in columns counted from the locale's first
    // day, and every cell that is not this month stays empty.
    const QDate today = QDate::currentDate();
    const QDate first(m_shown.year(), m_shown.month(), 1);
    const int offset = (first.dayOfWeek() - firstDay + 7) % 7;
    const int days = first.daysInMonth();
    painter.setFont(theme::arabicFont(11));
    for (int day = 1; day <= days; ++day) {
        const QDate date(m_shown.year(), m_shown.month(), day);
        const int index = offset + day - 1;
        const QRectF cell = dayRect(date);
        const bool isToday = (date == today);
        const bool isSelected = (date == m_selected);
        if (isSelected || isToday) {
            painter.setPen(QPen(theme::startButtonBorder(), 1));
            painter.setBrush(isSelected ? theme::startButtonBg() : theme::taskBg());
            painter.drawRoundedRect(cell.adjusted(2, 1, -2, -1), 6, 6);
            painter.setPen(QPen(theme::menuName()));
        } else {
            painter.setPen(QPen(theme::rowLabel()));
        }
        painter.drawText(cell, Qt::AlignCenter, m_locale.toString(day));
    }

    // The selected day in full, in both calendars, on one line under the grid.
    const qreal lineTop = kPadding + kHeaderHeight + kHijriHeight + kWeekdayHeight
        + kRows * kCellHeight;
    painter.setPen(QPen(theme::clockDate()));
    painter.setFont(theme::arabicFont(9.5));
    painter.drawText(QRectF(kPadding, lineTop, width() - 2 * kPadding, kDateLineHeight),
                     Qt::AlignCenter, fullDateText());
}

void CalendarPopup::mouseReleaseEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (previousRect().contains(pos)) {
        stepMonth(-1);
        return;
    }
    if (nextRect().contains(pos)) {
        stepMonth(1);
        return;
    }
    const int days = m_shown.daysInMonth();
    for (int day = 1; day <= days; ++day) {
        const QDate date(m_shown.year(), m_shown.month(), day);
        if (dayRect(date).contains(pos)) {
            select(date);
            return;
        }
    }
    QWidget::mouseReleaseEvent(event);
}

void CalendarPopup::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Escape:
        hide();
        event->accept();
        return;
    // Arabic reads right to left, so the right arrow walks back a day.
    case Qt::Key_Right:
        select(m_selected.addDays(-1));
        event->accept();
        return;
    case Qt::Key_Left:
        select(m_selected.addDays(1));
        event->accept();
        return;
    case Qt::Key_Down:
        select(m_selected.addDays(7));
        event->accept();
        return;
    case Qt::Key_Up:
        select(m_selected.addDays(-7));
        event->accept();
        return;
    case Qt::Key_PageUp:
        stepMonth(-1);
        event->accept();
        return;
    case Qt::Key_PageDown:
        stepMonth(1);
        event->accept();
        return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        // Picking a day keeps it: the line under the grid is the answer, and
        // there is no window to open.
        update();
        event->accept();
        return;
    default:
        break;
    }
    QWidget::keyPressEvent(event);
}

} // namespace sakhr
