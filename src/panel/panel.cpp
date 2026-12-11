#include "panel/panel.h"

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

constexpr int kStartButtonZone = 52;   // clickable width at the right end
constexpr int kQuickSettingsZone = 118; // clickable width at the left end
constexpr int kTaskButtonWidth = 250;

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

    // The start button is the shell's emblem, the same picture as the wallpaper.
    const assets::Image picture = assets::wallpaper();
    if (!picture.isNull())
        m_emblem = picture.pixmap.scaled(34, 34, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clockTimer->start(20000);
}

QSize Panel::sizeHint() const
{
    return QSize(1024, m_settings ? m_settings->panelHeight() : 44);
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
    painter.setBrush(theme::panelSurface(m_settings->transparencyPercent()));
    painter.drawRoundedRect(QRectF(0, 0, w, h + 16), 12, 12);

    painter.setPen(QPen(theme::line(), 1));
    painter.drawLine(QPointF(10, 0.5), QPointF(w - 10, 0.5));
    painter.setPen(Qt::NoPen);

    // The running window, left of the start button.
    const int taskWidth = qBound(120, w / 4, kTaskButtonWidth);
    const int taskX = w - kStartButtonZone - taskWidth - 8;
    const int taskY = 6;
    painter.setBrush(theme::tile());
    painter.drawRoundedRect(QRectF(taskX, taskY, taskWidth, h - 12), 9, 9);
    paintGlyph(painter, Glyph::Terminal, QRectF(taskX + 10, taskY + 6, 15, 15), QColor(210, 213, 216));
    painter.setPen(QPen(QColor(226, 226, 226)));
    painter.setFont(theme::arabicFont(12));
    painter.drawText(QRectF(taskX + 26, taskY, taskWidth - 44, h - 12),
                     Qt::AlignRight | Qt::AlignVCenter,
                     QStringLiteral("antarlinux@antarlinux — الطرفية"));
    painter.setPen(Qt::NoPen);

    // Tray, just right of the clock block.
    int trayX = 120;
    for (Glyph glyph : {Glyph::Wifi, Glyph::Volume}) {
        paintGlyph(painter, glyph, QRectF(trayX, 15, 14, 14), QColor(190, 195, 200));
        trayX += 22;
    }

    // Clock and date at the far left, in the order the mockup has them.
    painter.setLayoutDirection(Qt::LeftToRight);
    painter.setPen(QPen(QColor(235, 235, 235)));
    painter.setFont(theme::arabicFont(16));
    painter.drawText(QRectF(12, 4, 100, 20), Qt::AlignLeft | Qt::AlignVCenter, clockText());
    painter.setPen(QPen(QColor(150, 156, 162)));
    painter.setFont(theme::arabicFont(10));
    painter.drawText(QRectF(12, 23, 110, 16), Qt::AlignLeft | Qt::AlignVCenter, dateText());
    painter.setLayoutDirection(Qt::RightToLeft);

    // Start button.
    painter.setPen(Qt::NoPen);
    const qreal startX = w - 48;
    if (!m_emblem.isNull()) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(QRectF(startX, 5, 34, 34), m_emblem, m_emblem.rect());
    } else {
        painter.setBrush(theme::tile());
        painter.drawEllipse(QRectF(startX, 5, 34, 34));
        paintGlyph(painter, Glyph::Palm, QRectF(startX + 7, 12, 20, 20), QColor(222, 224, 226));
    }
}

void Panel::mouseReleaseEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    if (pos.x() >= width() - kStartButtonZone && pos.y() < height()) {
        emit startButtonClicked();
        return;
    }
    if (pos.x() <= kQuickSettingsZone) {
        emit quickSettingsRequested();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

} // namespace sakhr
