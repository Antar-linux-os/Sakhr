#include "panel/confirm.h"

#include <QFontMetrics>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QScreen>

#include "core/theme.h"

namespace sakhr {
namespace {

// The notice's own metrics: 392 wide, 16 padding, radius 8, one button 30 high.
// A question and a message are the same surface with a different answer, so they
// are the same size and the same greys.
constexpr int kWidth = 392;
constexpr int kPadding = 16;
constexpr int kTitleHeight = 26;
constexpr int kButtonHeight = 30;
constexpr int kButtonWidth = 104;

} // namespace

Confirm::Confirm(QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setFocusPolicy(Qt::StrongFocus);
}

QRectF Confirm::confirmRect() const
{
    return QRectF(kPadding, height() - kPadding - kButtonHeight, kButtonWidth, kButtonHeight);
}

QRectF Confirm::cancelRect() const
{
    return QRectF(kPadding + kButtonWidth + 8, height() - kPadding - kButtonHeight,
                  kButtonWidth, kButtonHeight);
}

void Confirm::ask(const QString &title, const QString &body)
{
    m_title = title;
    m_body = body;

    const QFontMetrics titleMetrics(theme::arabicFont(13, QFont::DemiBold));
    const QFontMetrics bodyMetrics(theme::arabicFont(11.5));
    const int textWidth = kWidth - 2 * kPadding;
    const QRect titleRect = titleMetrics.boundingRect(QRect(0, 0, textWidth, 1000),
                                                      Qt::AlignRight | Qt::TextWordWrap, m_title);
    const QRect bodyRect = bodyMetrics.boundingRect(QRect(0, 0, textWidth, 1000),
                                                    Qt::AlignRight | Qt::TextWordWrap, m_body);
    const int wanted = kPadding + qMax(kTitleHeight, titleRect.height()) + 8
        + qMax(bodyMetrics.lineSpacing(), bodyRect.height()) + 14 + kButtonHeight + kPadding;
    setFixedSize(kWidth, wanted);

    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect area = screen->availableGeometry();
        move(area.center().x() - width() / 2, area.top() + area.height() / 3 - wanted / 2);
    }
    show();
    raise();
    setFocus(Qt::OtherFocusReason);
}

void Confirm::paintEvent(QPaintEvent *)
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

    // The action wears the start button's fill, the way the shell marks the one
    // control that does something; the way out wears the ordinary one.
    painter.setPen(QPen(theme::startButtonBorder(), 1));
    painter.setBrush(theme::startButtonBg());
    painter.drawRoundedRect(confirmRect(), 6, 6);
    painter.setPen(QPen(theme::menuName()));
    painter.setFont(theme::arabicFont(11.5, QFont::DemiBold));
    painter.drawText(confirmRect(), Qt::AlignCenter, QStringLiteral("تأكيد"));

    painter.setPen(QPen(theme::powerBtnBorder(), 1));
    painter.setBrush(theme::powerBtnBg());
    painter.drawRoundedRect(cancelRect(), 6, 6);
    painter.setPen(QPen(theme::powerLabel()));
    painter.setFont(theme::arabicFont(11.5));
    painter.drawText(cancelRect(), Qt::AlignCenter, QStringLiteral("إلغاء"));
}

void Confirm::mouseReleaseEvent(QMouseEvent *event)
{
    const QPointF point = event->position();
    if (confirmRect().contains(point)) {
        hide();
        emit confirmed();
        return;
    }
    if (cancelRect().contains(point) || !rect().contains(event->pos())) {
        hide();
        emit cancelled();
    }
}

void Confirm::keyPressEvent(QKeyEvent *event)
{
    // Enter cancels too: the destructive answer is only ever a deliberate click
    // on the button that says what it does.
    if (event->key() == Qt::Key_Escape || event->key() == Qt::Key_Return
        || event->key() == Qt::Key_Enter) {
        hide();
        emit cancelled();
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

} // namespace sakhr
