#include "ui/frame.h"

#include <QApplication>
#include <QFont>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>

#include "core/glyphs.h"
#include "core/theme.h"
#include "ui/tokens.h"

namespace sakhr::ui {

QPalette lightPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, tokens::winBg);
    palette.setColor(QPalette::WindowText, tokens::winText);
    palette.setColor(QPalette::Base, tokens::fieldBg);
    palette.setColor(QPalette::AlternateBase, tokens::gridBg);
    palette.setColor(QPalette::Text, tokens::fieldText);
    palette.setColor(QPalette::PlaceholderText, tokens::fieldPlaceholder);
    palette.setColor(QPalette::Button, tokens::toolbarBg);
    palette.setColor(QPalette::ButtonText, tokens::fieldText);
    palette.setColor(QPalette::Highlight, tokens::sidebarItemSelectedBg);
    palette.setColor(QPalette::HighlightedText, tokens::sidebarItemSelectedFg);
    palette.setColor(QPalette::ToolTipBase, tokens::fieldBg);
    palette.setColor(QPalette::ToolTipText, tokens::fieldText);
    return palette;
}

void applyLightDefaults(QApplication &app)
{
    app.setLayoutDirection(Qt::RightToLeft);
    app.setFont(theme::arabicFont(tokens::fontField));
    app.setPalette(lightPalette());
}

void styleDialog(QMessageBox *box)
{
    if (!box)
        return;
    box->setPalette(lightPalette());
    box->setFont(theme::arabicFont(tokens::fontField));
    box->setLayoutDirection(Qt::RightToLeft);
    box->setStyleSheet(QStringLiteral(
        "QMessageBox { background: #eceef0; }"
        "QMessageBox QLabel { color: #2b2d30; }"
        "QPushButton { background: #e3e5e8; border: 1px solid #c2c6cb;"
        "  border-radius: 5px; padding: 5px 16px; color: #33363a; min-width: 72px; }"
        "QPushButton:hover { background: #d9dbde; }"
        "QPushButton:pressed { background: #cfd3d8; }"
        "QPushButton:default { border: 1px solid #9ea3a9; }"));
}

void setWarningGlyph(QMessageBox *box)
{
    if (!box)
        return;
    box->setIcon(QMessageBox::NoIcon);
    box->setIconPixmap(makeGlyphIcon(Glyph::Warning, 34, tokens::toolbarBg.darker(160))
                           .pixmap(34, 34));
}

namespace {

QPainterPath topRoundedRect(const QRectF &rect, qreal radius)
{
    QPainterPath path;
    path.moveTo(rect.left(), rect.bottom());
    path.lineTo(rect.left(), rect.top() + radius);
    path.quadTo(rect.topLeft(), QPointF(rect.left() + radius, rect.top()));
    path.lineTo(rect.right() - radius, rect.top());
    path.quadTo(rect.topRight(), QPointF(rect.right(), rect.top() + radius));
    path.lineTo(rect.right(), rect.bottom());
    path.closeSubpath();
    return path;
}

} // namespace

TitleBar::TitleBar(const QString &title, QWidget *parent)
    : QWidget(parent)
    , title_(title)
{
    setFixedHeight(tokens::titlebarHeight);
    setCursor(Qt::ArrowCursor);
}

void TitleBar::setTitle(const QString &title)
{
    title_ = title;
    update();
}

QRect TitleBar::dotRect(int index) const
{
    const int x = tokens::titlebarPadding + index * (tokens::titlebarDotSize + tokens::titlebarDotGap);
    const int y = (height() - tokens::titlebarDotSize) / 2;
    return QRect(x, y, tokens::titlebarDotSize, tokens::titlebarDotSize);
}

int TitleBar::dotAt(const QPoint &pos) const
{
    for (int i = 0; i < 3; ++i) {
        if (dotRect(i).adjusted(-3, -4, 3, 4).contains(pos))
            return i;
    }
    return -1;
}

void TitleBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF box(0, 0, width(), height());
    QPainterPath frame = topRoundedRect(box, tokens::radiusWindow);
    painter.setClipPath(frame);
    painter.fillPath(frame, tokens::titlebarBg);

    painter.setPen(QPen(tokens::titlebarBorderBottom, 1));
    painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));

    // The three dots, left to right: minimise, maximise, close.
    painter.setPen(Qt::NoPen);
    painter.setBrush(tokens::titlebarDot);
    for (int i = 0; i < 3; ++i) {
        const QRect dot = dotRect(i);
        painter.drawRoundedRect(QRectF(dot), tokens::radiusDot, tokens::radiusDot);
    }

    painter.setFont(theme::arabicFont(tokens::fontWindowTitle));
    painter.setPen(tokens::titlebarTitle);
    const QRect textRect(tokens::titlebarPadding, 0, width() - 2 * tokens::titlebarPadding, height());
    // AlignAbsolute: the title sits at the visual right in a right-to-left
    // window too, which is where the concept has it.
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter, title_);
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const int dot = dotAt(event->pos());
    if (dot == 0) {
        Q_EMIT minimizeClicked();
        return;
    }
    if (dot == 1) {
        Q_EMIT maximizeClicked();
        return;
    }
    if (dot == 2) {
        Q_EMIT closeClicked();
        return;
    }
    dragging_ = true;
    dragOffset_ = event->globalPosition().toPoint() - window()->frameGeometry().topLeft();
    event->accept();
}

void TitleBar::mouseMoveEvent(QMouseEvent *event)
{
    if (dragging_ && (event->buttons() & Qt::LeftButton)) {
        window()->move(event->globalPosition().toPoint() - dragOffset_);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    dragging_ = false;
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && dotAt(event->pos()) < 0) {
        Q_EMIT maximizeClicked();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

} // namespace sakhr::ui
