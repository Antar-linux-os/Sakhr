#include "panel/notice.h"

#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QScreen>
#include <QTimer>

#include "core/theme.h"

namespace sakhr {
namespace {

// No token covers a message box: the mockup has no such surface. The metrics
// are the start menu's own (392 wide, 14 padding, radius 8) so it reads as part
// of the same interface, and the colours are tokens already in use.
constexpr int kWidth = 392;
constexpr int kPadding = 16;
constexpr int kTitleHeight = 26;
constexpr int kButtonHeight = 30;
constexpr int kDismissAfterMs = 7000;

} // namespace

Notice::Notice(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setAttribute(Qt::WA_ShowWithoutActivating, false);
    setFocusPolicy(Qt::StrongFocus);

    m_dismiss = new QTimer(this);
    m_dismiss->setSingleShot(true);
    connect(m_dismiss, &QTimer::timeout, this, &QWidget::hide);
}

void Notice::layoutForText()
{
    const QFontMetrics titleMetrics(theme::arabicFont(13, QFont::DemiBold));
    const QFontMetrics bodyMetrics(theme::arabicFont(11.5));
    const int textWidth = kWidth - 2 * kPadding;
    const QRect titleRect = titleMetrics.boundingRect(QRect(0, 0, textWidth, 1000),
                                                      Qt::AlignRight | Qt::TextWordWrap, m_title);
    const QRect bodyRect = bodyMetrics.boundingRect(QRect(0, 0, textWidth, 1000),
                                                    Qt::AlignRight | Qt::TextWordWrap, m_body);
    const int height = kPadding + qMax(kTitleHeight, titleRect.height()) + 8
        + qMax(bodyMetrics.lineSpacing(), bodyRect.height()) + 14 + kButtonHeight + kPadding;
    setFixedSize(kWidth, height);
}

void Notice::present(const QString &title, const QString &body, bool animated)
{
    m_title = title;
    m_body = body;
    layoutForText();

    const QScreen *screen = QGuiApplication::primaryScreen();
    if (screen) {
        const QRect area = screen->availableGeometry();
        move(area.center().x() - width() / 2, area.top() + area.height() / 3 - height() / 2);
    }

    setWindowOpacity(animated ? 0.0 : 1.0);
    show();
    raise();
    setFocus(Qt::OtherFocusReason);
    if (animated) {
        for (int step = 1; step <= 4; ++step)
            setWindowOpacity(step / 4.0);
    }
    m_dismiss->start(kDismissAfterMs);
}

void Notice::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(QPen(theme::menuBorder(), 1));
    painter.setBrush(theme::menuBg());
    painter.drawRoundedRect(QRectF(0.5, 0.5, width() - 1, height() - 1), 8, 8);

    const int textWidth = width() - 2 * kPadding;
    int y = kPadding;

    painter.setPen(QPen(theme::menuName()));
    painter.setFont(theme::arabicFont(13, QFont::DemiBold));
    const QRect titleRect(kPadding, y, textWidth, kTitleHeight);
    painter.drawText(titleRect, Qt::AlignRight | Qt::AlignVCenter | Qt::TextWordWrap, m_title);
    y += qMax(kTitleHeight, QFontMetrics(theme::arabicFont(13, QFont::DemiBold))
                                .boundingRect(titleRect, Qt::AlignRight | Qt::TextWordWrap, m_title)
                                .height());
    y += 8;

    painter.setPen(QPen(theme::rowLabel()));
    painter.setFont(theme::arabicFont(11.5));
    const QRect bodyRect(kPadding, y, textWidth, height() - y - kPadding - kButtonHeight - 14);
    painter.drawText(bodyRect, Qt::AlignRight | Qt::AlignTop | Qt::TextWordWrap, m_body);

    const QRectF button(width() - kPadding - 96, height() - kPadding - kButtonHeight, 96, kButtonHeight);
    painter.setPen(QPen(theme::powerBtnBorder(), 1));
    painter.setBrush(theme::powerBtnBg());
    painter.drawRoundedRect(button, 6, 6);
    painter.setPen(QPen(theme::powerLabel()));
    painter.setFont(theme::arabicFont(11.5));
    painter.drawText(button, Qt::AlignCenter, QStringLiteral("حسناً"));
}

void Notice::mouseReleaseEvent(QMouseEvent *event)
{
    if (rect().contains(event->pos()))
        hide();
}

void Notice::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Return
        || event->key() == Qt::Key_Enter) {
        hide();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

} // namespace sakhr
