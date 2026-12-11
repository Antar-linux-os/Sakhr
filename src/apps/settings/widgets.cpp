#include "widgets.h"

#include <QFontMetrics>
#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>

#include "core/theme.h"
#include "tokens.h"

namespace sakhr::settings {

// ---- ToggleSwitch -----------------------------------------------------------

ToggleSwitch::ToggleSwitch(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(tokens::toggleTrackWidth, tokens::toggleTrackHeight);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
}

void ToggleSwitch::setOn(bool on)
{
    if (on_ == on)
        return;
    on_ = on;
    update();
    Q_EMIT toggled(on_);
}

void ToggleSwitch::focusInEvent(QFocusEvent *event)
{
    focusRing_ = (event->reason() == Qt::TabFocusReason
                  || event->reason() == Qt::BacktabFocusReason);
    update();
    QWidget::focusInEvent(event);
}

void ToggleSwitch::focusOutEvent(QFocusEvent *event)
{
    focusRing_ = false;
    update();
    QWidget::focusOutEvent(event);
}

void ToggleSwitch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal radius = height() / 2.0;
    const QRectF track(0, 0, width(), height());
    painter.setPen(Qt::NoPen);
    painter.setBrush(on_ ? tokens::toggleTrackOn : tokens::toggleTrack);
    painter.drawRoundedRect(track, radius, radius);

    const qreal inset = tokens::toggleKnobInset;
    const qreal knob = tokens::toggleKnobSize;
    // Off puts the knob at the right (the start of a right-to-left row), on
    // puts it at the left.
    const qreal x = on_ ? inset : width() - inset - knob;
    painter.setBrush(tokens::toggleKnob);
    painter.drawEllipse(QRectF(x, (height() - knob) / 2.0, knob, knob));

    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(tokens::sidebarItemSelectedFg, 1));
        painter.drawRoundedRect(track.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    }
}

void ToggleSwitch::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setOn(!on_);
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void ToggleSwitch::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Space || event->key() == Qt::Key_Return) {
        setOn(!on_);
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

QSize ToggleSwitch::sizeHint() const
{
    return QSize(tokens::toggleTrackWidth, tokens::toggleTrackHeight);
}

// ---- TokenSlider ------------------------------------------------------------

TokenSlider::TokenSlider(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(tokens::sliderRailHeight + 8 + tokens::sliderMarkHeight);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
}

void TokenSlider::setValue(int value)
{
    const int clamped = qBound(0, value, 100);
    if (clamped == value_)
        return;
    value_ = clamped;
    update();
    Q_EMIT valueChanged(value_);
}

void TokenSlider::setFromPosition(int x)
{
    const qreal knob = tokens::sliderKnobSize;
    const qreal usable = width() - knob;
    if (usable <= 0)
        return;
    const qreal position = qBound(0.0, (x - knob / 2.0) / usable, 1.0);
    // Right to left: the right end is zero.
    setValue(qRound((1.0 - position) * 100));
}

void TokenSlider::focusInEvent(QFocusEvent *event)
{
    focusRing_ = (event->reason() == Qt::TabFocusReason
                  || event->reason() == Qt::BacktabFocusReason);
    update();
    QWidget::focusInEvent(event);
}

void TokenSlider::focusOutEvent(QFocusEvent *event)
{
    focusRing_ = false;
    update();
    QWidget::focusOutEvent(event);
}

void TokenSlider::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const qreal knob = tokens::sliderKnobSize;
    const qreal railY = knob / 2.0;
    const QRectF rail(knob / 2.0, railY - tokens::sliderRailHeight / 2.0,
                      width() - knob, tokens::sliderRailHeight);

    painter.setPen(Qt::NoPen);
    painter.setBrush(tokens::sliderRail);
    painter.drawRoundedRect(rail, tokens::sliderRailHeight / 2.0, tokens::sliderRailHeight / 2.0);

    const qreal usable = width() - knob;
    const qreal x = knob / 2.0 + (1.0 - value_ / 100.0) * usable;

    // Zero is at the right, so the filled part runs from the right end to the
    // knob: no fill at بدون, the whole rail at عالية.
    painter.setBrush(tokens::sliderFill);
    const QRectF filled(x, rail.top(), rail.right() - x, rail.height());
    painter.drawRoundedRect(filled, tokens::sliderRailHeight / 2.0, tokens::sliderRailHeight / 2.0);

    painter.setBrush(tokens::sliderKnob);
    painter.setPen(QPen(tokens::sliderKnobBorder, 1));
    painter.drawEllipse(QRectF(x - knob / 2.0, railY - knob / 2.0, knob, knob));

    painter.setFont(theme::arabicFont(tokens::fontSliderMark));
    painter.setPen(tokens::sliderMarks);
    const qreal marksTop = railY + knob / 2.0 + 4;
    const QRectF marks(0, marksTop, width(), tokens::sliderMarkHeight);
    // Absolute alignment: بدون at the visual right (zero), عالية at the left,
    // as the concept draws them. A right-to-left painter would mirror these.
    painter.drawText(marks, Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignTop,
                     QStringLiteral("بدون"));
    painter.drawText(marks, Qt::AlignHCenter | Qt::AlignTop, QStringLiteral("متوسطة"));
    painter.drawText(marks, Qt::AlignLeft | Qt::AlignAbsolute | Qt::AlignTop,
                     QStringLiteral("عالية"));

    if (drawsFocusRing()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(tokens::sidebarItemSelectedFg, 1));
        painter.drawEllipse(QRectF(x - knob / 2.0, railY - knob / 2.0, knob, knob));
    }
}

void TokenSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        setFromPosition(event->pos().x());
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void TokenSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (event->buttons() & Qt::LeftButton) {
        setFromPosition(event->pos().x());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TokenSlider::keyPressEvent(QKeyEvent *event)
{
    // In a right-to-left row, the left arrow raises the value.
    if (event->key() == Qt::Key_Left)
        setValue(value_ + 5);
    else if (event->key() == Qt::Key_Right)
        setValue(value_ - 5);
    else {
        QWidget::keyPressEvent(event);
        return;
    }
    event->accept();
}

QSize TokenSlider::sizeHint() const
{
    // The rail, the gap under it, then the marks in full: a shorter widget
    // clips them to their tops, which reads as a row of dots.
    return QSize(240, tokens::sliderKnobSize + 4 + tokens::sliderMarkHeight);
}

} // namespace sakhr::settings
