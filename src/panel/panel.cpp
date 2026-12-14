#include "panel/panel.h"

#include <QColor>
#include <QContextMenuEvent>
#include <QDate>
#include <QHelpEvent>
#include <QMenu>
#include <QStandardPaths>
#include <QToolTip>
#include <QFont>
#include <QLocale>
#include <QMouseEvent>
#include <QPainter>

#include <ctime>
#include <QPen>
#include <QTime>
#include <QTimer>

#include "core/appicon.h"
#include "core/assets.h"
#include "core/hijricalendar.h"
#include "core/glyphs.h"
#include "core/settingsstore.h"
#include "core/systemstate.h"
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
// docs/design-tokens.md: pinned-btn 32 x 34, gap 5.
constexpr int kPinnedWidth = 32;
constexpr int kPinnedHeight = 34;
constexpr int kPinnedGap = 5;

// The window's own class decides its mark. Nothing is guessed from the title,
// which the application writes and can say anything: an unknown program gets a
// neutral mark instead of the wrong one.
Glyph glyphForClass(const QString &wmClass)
{
    static const struct { const char *name; Glyph glyph; } known[] = {
        {"xterm", Glyph::Terminal}, {"uxterm", Glyph::Terminal},
        {"alacritty", Glyph::Terminal}, {"kitty", Glyph::Terminal},
        {"foot", Glyph::Terminal}, {"gnome-terminal", Glyph::Terminal},
        {"konsole", Glyph::Terminal}, {"xfce4-terminal", Glyph::Terminal},
        {"sakhr-terminal", Glyph::Terminal},
        {"firefox", Glyph::Browser}, {"chromium", Glyph::Browser},
        {"google-chrome", Glyph::Browser}, {"brave-browser", Glyph::Browser},
        {"epiphany", Glyph::Browser},
        {"sakhr-filemanager", Glyph::Files}, {"thunar", Glyph::Files},
        {"nautilus", Glyph::Files}, {"pcmanfm", Glyph::Files},
        {"sakhr-settings", Glyph::Settings},
        {"audacious", Glyph::Music}, {"vlc", Glyph::Music}, {"mpv", Glyph::Music},
        {"rhythmbox", Glyph::Music},
    };
    for (const auto &entry : known) {
        if (wmClass == QLatin1String(entry.name))
            return entry.glyph;
    }
    return Glyph::Grid;
}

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
    setMouseTracking(true);

    // The logo Yahya sent, not a drawing of it. The token says 26 inside the
    // 44x34 start button, but his mark carries fine fronds that close up at that
    // size, so it is drawn at 30: the largest that still leaves the button's own
    // padding, and he chose this over a simplified small cut.
    m_emblem = assets::logo(30, QColor(0xcd, 0xd1, 0xd6));

    m_clockTimer = new QTimer(this);
    connect(m_clockTimer, &QTimer::timeout, this, qOverload<>(&QWidget::update));
    m_clockTimer->start(20000);

    // Twice a second is enough for a task list to feel alive on a machine this
    // slow, and cheap enough not to show up in the measurement.
    m_windowTimer = new QTimer(this);
    connect(m_windowTimer, &QTimer::timeout, this, &Panel::refreshWindows);
    m_windowTimer->start(500);
    m_pinned = pinnedCommands();
    m_windowsAvailable = WindowList::available();
    refreshWindows();

    // The sound server and the link are asked every three seconds: often enough
    // to notice, rarely enough to stay invisible on a weak machine.
    m_trayTimer = new QTimer(this);
    connect(m_trayTimer, &QTimer::timeout, this, &Panel::refreshTray);
    if (m_settings) {
        connect(m_settings, &SettingsStore::arabicDigitsChanged, this, qOverload<>(&QWidget::update));
        connect(m_settings, &SettingsStore::hijriCalendarChanged, this, qOverload<>(&QWidget::update));
    }
    m_trayTimer->start(3000);
    refreshTray();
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
    // The task buttons start left of the two pinned buttons.
    int right = width() - kPanelPadding - kStartButtonWidth - 6 - 2 * (kPinnedWidth + kPinnedGap);
    for (int i = 0; i < m_windows.size(); ++i) {
        const int buttonWidth = qBound(120, width() / 5, kTaskMaxWidth);
        if (right - buttonWidth < kQuickZone + 140)
            break; // no room left before the tray and the clock
        rects.append(QRectF(right - buttonWidth, (h - kTaskHeight) / 2.0, buttonWidth, kTaskHeight));
        right -= buttonWidth + 6;
    }
    return rects;
}

void Panel::refreshTray()
{
    // The pinned buttons can be changed from the Settings app while the shell is
    // running, so they are re-read with the tray rather than only at startup.
    const QVector<QString> pinned = pinnedCommands();
    if (pinned != m_pinned) {
        m_pinned = pinned;
        update();
    }

    const TrayState next = SystemState::read();
    if (next.online == m_tray.online && next.wifiBars == m_tray.wifiBars
        && next.networkName == m_tray.networkName && next.volume == m_tray.volume
        && next.muted == m_tray.muted && next.knownVolume == m_tray.knownVolume
        && next.knownNetwork == m_tray.knownNetwork)
        return;
    m_tray = next;
    update();
}

QVector<QRectF> Panel::trayRects() const
{
    QVector<QRectF> rects;
    const int h = height();
    int trayX = kQuickZone + 10;
    for (int i = 0; i < 2; ++i) {
        rects.append(QRectF(trayX, (h - 15) / 2.0, 15, 15));
        trayX += 15 + 13;
    }
    return rects;
}

QVector<QRectF> Panel::pinnedRects() const
{
    QVector<QRectF> rects;
    const int h = height();
    const int startLeft = width() - kPanelPadding - kStartButtonWidth;
    int right = startLeft - 6;
    for (int i = 0; i < 2; ++i) {
        rects.append(QRectF(right - kPinnedWidth, (h - kPinnedHeight) / 2.0, kPinnedWidth,
                            kPinnedHeight));
        right -= kPinnedWidth + kPinnedGap;
    }
    return rects;
}

QVector<QString> Panel::pinnedCommands() const
{
    // The store is the only truth. An empty key means no button: the Settings
    // page offers "empty" so a person can remove one, and a fallback here would
    // put it back with something they did not choose. The defaults for a fresh
    // machine are written once, by applyFirstRunDefaults(), not at paint time.
    QVector<QString> commands;
    for (int i = 0; i < 2; ++i)
        commands.append(m_settings->pinnedCommand(i));
    return commands;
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
    // The tray's real state rides along: the probe checks the numbers the
    // glyphs are drawn from, not the glyphs.
    const QString network = !m_tray.knownNetwork ? QStringLiteral("unknown")
        : !m_tray.online                        ? QStringLiteral("down")
        : m_tray.wifiBars > 0                   ? QStringLiteral("wifi")
                                                : QStringLiteral("wired");
    // The pinned buttons answer for themselves: where they are on the screen and
    // what the store currently says. A probe that computes the rect from the
    // token instead of asking gets a test of its own arithmetic, which is how
    // the tray marks were clicked in the wrong place once already.
    QStringList pinnedPlaces;
    for (const QRectF &rect : pinnedRects()) {
        const QPoint topLeft = mapToGlobal(QPoint(int(rect.left()), int(rect.top())));
        pinnedPlaces.append(QStringLiteral("%1,%2,%3").arg(topLeft.x()).arg(topLeft.y()).arg(int(rect.width())));
    }
    QStringList pinnedValues;
    for (const QString &command : m_pinned)
        pinnedValues.append(command.isEmpty() ? QStringLiteral("-") : command);
    // What each pinned button resolved its mark to: the entry's Icon= name and
    // the file the theme gave back, or - when there is no mark at all. A probe
    // that cannot see this would be guessing that an icon was drawn.
    QStringList pinnedIcons;
    for (const QString &command : m_pinned) {
        if (command.isEmpty()) {
            pinnedIcons.append(QStringLiteral("-"));
            continue;
        }
        const AppIcon icon = iconForCommand(command);
        if (icon.name.isEmpty())
            pinnedIcons.append(QStringLiteral("-"));
        else if (icon.file.isEmpty())
            pinnedIcons.append(icon.name);
        else
            pinnedIcons.append(icon.name + QLatin1Char('@') + icon.file);
    }

    return QStringLiteral("tasks=%1 shown=%2 active=%3 rects=%4 net=%5 bars=%6 vol=%7 mute=%8 "
                          "mixer=%9 pinned=%10 pinned-rects=%11 pinned-cmd=%12 pinned-icons=%13")
        .arg(m_windows.size())
        .arg(rects.size())
        .arg(active)
        .arg(rects.join(QLatin1Char(';')))
        .arg(network)
        .arg(m_tray.wifiBars)
        .arg(m_tray.knownVolume ? QString::number(m_tray.volume) : QStringLiteral("unknown"))
        .arg(m_tray.muted ? 1 : 0)
        .arg(SystemState::mixerAvailable() ? QStringLiteral("yes") : QStringLiteral("no"))
        .arg(m_pinned.size() - int(m_pinned.count(QString())))
        .arg(pinnedPlaces.join(QLatin1Char(';')))
        .arg(pinnedValues.join(QLatin1Char('|')))
        .arg(pinnedIcons.join(QLatin1Char('|')));
}

QSize Panel::sizeHint() const
{
    return QSize(1024, m_settings ? m_settings->panelHeight() : 46);
}

namespace {
// The digits the panel draws. Arabic Windows ships with 0-9 and Arabic-Indic
// digits are a choice, so this is off unless the settings say otherwise.
QString inDigits(const QString &text, bool arabicDigits)
{
    if (!arabicDigits)
        return text;
    QString out = text;
    static const QChar western[] = {'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'};
    for (int i = 0; i < 10; ++i) {
        const QChar eastern(0x0660 + i);
        out.replace(western[i], eastern);
    }
    return out;
}
} // namespace

QString Panel::clockText() const
{
    // The zone is read again on every tick: a machine whose zone is changed has
    // to show the new time without the session being restarted, and the C
    // library caches the zone until it is asked to look again.
    tzset();
    const QTime now = QTime::currentTime();
    int hour = now.hour() % 12;
    if (hour == 0)
        hour = 12;
    const QString suffix = now.hour() >= 12 ? QStringLiteral("م") : QStringLiteral("ص");
    const bool arabicDigits = m_settings && m_settings->arabicDigits();
    return QStringLiteral("%1:%2 %3")
        .arg(inDigits(QString::number(hour), arabicDigits))
        .arg(inDigits(QStringLiteral("%1").arg(now.minute(), 2, 10, QLatin1Char('0')), arabicDigits))
        .arg(suffix);
}

QString Panel::dateText() const
{
    const QDate today = QDate::currentDate();
    static const QLocale arabic(QLocale::Arabic, QLocale::Egypt);
    const bool arabicDigits = m_settings && m_settings->arabicDigits();
    QString day = arabic.dayName(today.dayOfWeek(), QLocale::LongFormat);
    if (day.isEmpty())
        day = QLocale(QLocale::English).dayName(today.dayOfWeek(), QLocale::LongFormat);

    // The Hijri line is the same shape as the Gregorian one: day name, day,
    // month, year, from the tables the calendar popup already draws with.
    if (m_settings && m_settings->hijriCalendar()) {
        const HijriDate hijri = hijriDate(today);
        return inDigits(QStringLiteral("%1 %2 %3 %4")
                            .arg(day)
                            .arg(hijri.day)
                            .arg(hijriMonthName(hijri.month))
                            .arg(hijri.year),
                        arabicDigits);
    }

    QString month = arabic.monthName(today.month(), QLocale::LongFormat);
    if (month.isEmpty())
        month = QLocale(QLocale::English).monthName(today.month(), QLocale::LongFormat);
    return inDigits(QStringLiteral("%1 %2 %3 %4")
                        .arg(day)
                        .arg(today.day())
                        .arg(month)
                        .arg(today.year()),
                    arabicDigits);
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

    // The two pinned buttons, left of the start button: 32x34, gap 5, the
    // token's own metrics. An empty slot draws nothing at all rather than a
    // button that cannot do anything.
    const QVector<QRectF> pinned = pinnedRects();
    for (int i = 0; i < pinned.size(); ++i) {
        if (i >= m_pinned.size() || m_pinned.at(i).isEmpty())
            continue;
        const QRectF &rect = pinned.at(i);
        painter.setPen(QPen(i == m_hoveredPinned ? theme::startButtonBorder() : theme::taskBorder(), 1));
        painter.setBrush(theme::taskBg());
        painter.drawRoundedRect(rect, kTaskRadius, kTaskRadius);
        // The program's own mark, from the Icon= of its .desktop entry, resolved
        // through the icon theme. The neutral mark is only for a button whose
        // program has no entry or whose entry names no icon: a guess at a file
        // name is how a button ends up wearing someone else's picture.
        const AppIcon icon = iconForCommand(m_pinned.at(i));
        bool drew = false;
        if (!icon.file.isEmpty()) {
            const QPixmap mark(icon.file);
            if (!mark.isNull()) {
                painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
                painter.drawPixmap(QRectF(rect.center().x() - 11, rect.center().y() - 11, 22, 22),
                                   mark, QRectF(mark.rect()));
                drew = true;
            }
        }
        if (!drew)
            paintGlyph(painter, Glyph::Dot,
                       QRectF(rect.center().x() - 11, rect.center().y() - 11, 22, 22),
                       theme::pinnedIcon());
        painter.setPen(Qt::NoPen);
    }

    // One button per open window, left of the start button: height 34, radius 6.
    // The active one wears the start button's fill, so "which window am I in" is
    // answered by the same two greys the bar already uses.
    const QVector<QRectF> tasks = taskRects();
    for (int i = 0; i < tasks.size() && i < m_windows.size(); ++i) {
        const QRectF &taskRect = tasks.at(i);
        const WindowInfo &window = m_windows.at(i);
        // Three states, told apart without inventing a colour: the window you
        // are in wears the start button's fill, the one under the pointer wears
        // its border, and a minimised window keeps the plain fill with its mark
        // and title drawn dimmer.
        const bool hovered = (i == m_hoveredTask);
        painter.setPen(QPen((window.active || hovered) ? theme::startButtonBorder() : theme::taskBorder(), 1));
        painter.setBrush(window.active ? theme::startButtonBg() : theme::taskBg());
        painter.drawRoundedRect(taskRect, kTaskRadius, kTaskRadius);
        const QColor mark = window.hidden ? theme::taskBorder() : theme::taskIcon();
        paintGlyph(painter, glyphForClass(window.wmClass),
                   QRectF(taskRect.right() - 11 - 16, taskRect.center().y() - 8, 16, 16), mark);
        painter.setPen(QPen(window.hidden ? theme::taskBorder() : theme::taskLabel()));
        painter.setFont(theme::arabicFont(11.5));
        const QString label = painter.fontMetrics().elidedText(
            window.title, Qt::ElideRight, int(taskRect.width() - 11 - 11 - 16 - 6));
        painter.drawText(QRectF(taskRect.left() + 11, taskRect.top(),
                                taskRect.width() - 11 - 11 - 16 - 6, taskRect.height()),
                         Qt::AlignRight | Qt::AlignVCenter, label);
        painter.setPen(Qt::NoPen);
    }

    // Windows that did not fit are counted, not dropped in silence: a bar that
    // hides work is a bar that lies about it.
    if (m_windows.size() > tasks.size() && !tasks.isEmpty()) {
        const int extra = int(m_windows.size() - tasks.size());
        const QRectF more(tasks.last().left() - 6 - 34, (h - kTaskHeight) / 2.0, 34, kTaskHeight);
        painter.setPen(QPen(theme::taskBorder(), 1));
        painter.setBrush(theme::taskBg());
        painter.drawRoundedRect(more, kTaskRadius, kTaskRadius);
        painter.setPen(QPen(theme::taskLabel()));
        painter.setFont(theme::arabicFont(10.5));
        painter.drawText(more, Qt::AlignCenter, QStringLiteral("+%1").arg(extra));
        painter.setPen(Qt::NoPen);
    }

    // No window list means this is not a session we can see windows in. The bar
    // says so instead of leaving an empty stretch that looks alive.
    if (!m_windowsAvailable) {
        const qreal noteLeft = kQuickZone + 150;
        const QRectF note(noteLeft, 0, qMax(0.0, w - noteLeft - kStartZone - 8), h);
        painter.setPen(QPen(theme::taskLabel()));
        painter.setFont(theme::arabicFont(10));
        painter.drawText(note, Qt::AlignRight | Qt::AlignVCenter,
                         QStringLiteral("منطقة المهام — X11 بس لحد دلوقتي"));
        painter.setPen(Qt::NoPen);
    }

    // Tray, right of the clock block: 15 px icons, 13 px apart. A mark the
    // machine will not answer for, or one that is switched off, carries a slash:
    // the bar says "no network" or "no sound" instead of looking alive.
    const QVector<QRectF> tray = trayRects();
    const bool networkOff = !m_tray.knownNetwork || !m_tray.online;
    const bool volumeOff = !m_tray.knownVolume || m_tray.muted;
    for (int i = 0; i < tray.size(); ++i) {
        const QRectF &rect = tray.at(i);
        paintGlyph(painter, i == 0 ? Glyph::Wifi : Glyph::Volume, rect, theme::trayIcon());
        const bool off = i == 0 ? networkOff : volumeOff;
        if (off) {
            painter.setPen(QPen(theme::trayIcon(), 1.6));
            painter.drawLine(QPointF(rect.left() + 1, rect.bottom() - 1),
                             QPointF(rect.right() - 1, rect.top() + 1));
        }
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

bool Panel::event(QEvent *event)
{
    if (event->type() == QEvent::ToolTip) {
        auto *help = static_cast<QHelpEvent *>(event);
        const QPointF pos = help->pos();
        QString text;
        const QVector<QRectF> tray = trayRects();
        if (tray.size() == 2 && tray.at(0).adjusted(-4, -8, 4, 8).contains(pos)) {
            if (!m_tray.knownNetwork)
                text = QStringLiteral("الشبكة: مش قادر أقراها");
            else if (!m_tray.online)
                text = QStringLiteral("الشبكة: مفيش اتصال");
            else if (m_tray.wifiBars > 0)
                text = QStringLiteral("الشبكة: %1 لاسلكي، الإشارة %2 من ٤")
                           .arg(m_tray.networkName).arg(m_tray.wifiBars);
            else
                text = QStringLiteral("الشبكة: %1 سلك").arg(m_tray.networkName);
        } else if (tray.size() == 2 && tray.at(1).adjusted(-4, -8, 4, 8).contains(pos)) {
            if (!SystemState::mixerAvailable())
                text = QStringLiteral("الصوت: مفيش خلاط على الجهاز");
            else if (!m_tray.knownVolume)
                text = QStringLiteral("الصوت: الخلاط مش بيرد");
            else if (m_tray.muted)
                text = QStringLiteral("الصوت: مكتوم");
            else
                text = QStringLiteral("الصوت: %1%").arg(m_tray.volume);
        }
        if (!text.isEmpty()) {
            QToolTip::showText(help->globalPos(), text, this);
            return true;
        }
        QToolTip::hideText();
    }
    return QWidget::event(event);
}

void Panel::contextMenuEvent(QContextMenuEvent *event)
{
    const QPointF pos = event->pos();
    const QVector<QRectF> tasks = taskRects();
    for (int i = 0; i < tasks.size() && i < m_windows.size(); ++i) {
        if (!tasks.at(i).contains(pos))
            continue;
        const WindowInfo window = m_windows.at(i);
        auto *menu = new QMenu(this);
        menu->setAttribute(Qt::WA_DeleteOnClose);
        QAction *raise = menu->addAction(QStringLiteral("تكبير"));
        QAction *minimise = menu->addAction(QStringLiteral("تصغير"));
        menu->addSeparator();
        QAction *close = menu->addAction(QStringLiteral("إغلاق"));
        QAction *pin = menu->addAction(QStringLiteral("تثبيت في البانل"));
        QAction *chosen = menu->exec(event->globalPos());
        if (chosen == raise)
            WindowList::activate(window.id);
        else if (chosen == minimise)
            WindowList::minimise(window.id);
        else if (chosen == close)
            WindowList::close(window.id);
        else if (chosen == pin)
            emit noticeRequested(QStringLiteral("تثبيت في البانل"),
                                 QStringLiteral("تثبيت نافذة في البانل لسه مش متبني. الزرارين "
                                                "المثبتين بيتغيّروا من الإعدادات."));
        return;
    }
    QWidget::contextMenuEvent(event);
}

void Panel::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    const QVector<QRectF> tasks = taskRects();
    int hovered = -1;
    for (int i = 0; i < tasks.size() && i < m_windows.size(); ++i) {
        if (tasks.at(i).contains(pos)) {
            hovered = i;
            break;
        }
    }
    int hoveredPinned = -1;
    const QVector<QRectF> pinned = pinnedRects();
    for (int i = 0; i < pinned.size(); ++i) {
        if (pinned.at(i).contains(pos) && i < m_pinned.size() && !m_pinned.at(i).isEmpty()) {
            hoveredPinned = i;
            break;
        }
    }
    if (hovered != m_hoveredTask || hoveredPinned != m_hoveredPinned) {
        m_hoveredTask = hovered;
        m_hoveredPinned = hoveredPinned;
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void Panel::leaveEvent(QEvent *event)
{
    if (m_hoveredTask != -1 || m_hoveredPinned != -1) {
        m_hoveredTask = -1;
        m_hoveredPinned = -1;
        update();
    }
    QWidget::leaveEvent(event);
}

void Panel::mouseReleaseEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();
    // TEMPORARY, for the pinned-button investigation: every release is logged with
    // its position, because a click that arrives and matches nothing looks exactly
    // like a click that never arrives from everywhere except here. Remove once the
    // question is answered - it writes a line per click.
    qWarning("sakhr-panel: release %d,%d panel %dx%d", int(pos.x()), int(pos.y()), width(), height());
    if (pos.x() >= width() - kStartZone && pos.y() < height()) {
        emit startButtonClicked();
        return;
    }
    // The clock and its date are the calendar; the two marks are the quick
    // settings, the same panel the volume and the network are set in.
    if (QRectF(kPanelPadding - 4, 0, 106, height()).contains(pos)) {
        emit calendarRequested();
        return;
    }
    const QVector<QRectF> pinned = pinnedRects();
    // A click in the pinned strip says so, with the position and what it found.
    // The pinned buttons were reported dead - no window, no notice, nothing in
    // this log - and the only way to tell "the panel never saw the click" from
    // "it saw it and matched nothing" is for the panel to say which. The strip is
    // the pinned buttons plus the gap before the start button, so a normal click
    // elsewhere on the panel writes nothing.
    const double stripLeft = width() - kStartZone - 2 * (kPinnedWidth + kPinnedGap) - 20;
    if (pos.x() >= stripLeft)
        qWarning("sakhr-panel: release at %d,%d in the pinned strip (panel %dx%d)",
                 int(pos.x()), int(pos.y()), width(), height());
    for (int i = 0; i < pinned.size() && i < m_pinned.size(); ++i) {
        if (pinned.at(i).contains(pos)) {
            qWarning("sakhr-panel: pinned %d rect %.0f,%.0f %.0fx%.0f command [%s]",
                     i, pinned.at(i).left(), pinned.at(i).top(), pinned.at(i).width(),
                     pinned.at(i).height(), qUtf8Printable(m_pinned.at(i)));
            if (!m_pinned.at(i).isEmpty())
                emit pinnedRequested(m_pinned.at(i));
            return;
        }
    }
    const QVector<QRectF> tray = trayRects();
    for (int i = 0; i < tray.size(); ++i) {
        if (!tray.at(i).adjusted(-4, -8, 4, 8).contains(pos))
            continue;
        if (i == 0)
            emit networkRequested();
        else
            emit quickSettingsRequested();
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
