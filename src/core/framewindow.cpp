#include "core/framewindow.h"

#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kBarHeight = 30;
constexpr int kBorder = 1;
constexpr int kDotSize = 9;
constexpr int kDotGap = 12;
constexpr int kDotLeft = 10;

// The dots are drawn, not widgets, so the bar stays one flat surface: the same
// nine pixels the concept draws, in the same place, at any scale.
QVector<QRect> dotRects(const QRect &bar)
{
    QVector<QRect> rects;
    int x = bar.left() + kDotLeft;
    const int y = bar.top() + (bar.height() - kDotSize) / 2;
    for (int i = 0; i < 3; ++i) {
        rects.append(QRect(x, y, kDotSize, kDotSize));
        x += kDotSize + kDotGap;
    }
    return rects;
}

} // namespace

FrameWindow::FrameWindow(const QString &title, QWidget *parent)
    : QWidget(parent, Qt::Window | Qt::FramelessWindowHint)
{
    // Frameless: the window manager must not add its own bar above ours. On
    // X11 this sets the Motif hints openbox reads, so the window arrives with
    // no decoration and no application icon.
    setAttribute(Qt::WA_TranslucentBackground, false);
    setWindowTitle(title);

    m_bar = new QWidget(this);
    m_bar->setFixedHeight(kBarHeight);
    m_titleText = title;

    m_content = new QWidget(this);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(kBorder, kBorder, kBorder, kBorder);
    layout->setSpacing(0);
    layout->addWidget(m_bar);
    layout->addWidget(m_content, 1);

    // The bar is laid out left to right even in an RTL application: the dots
    // keep the order the concept draws them in.
    m_bar->setLayoutDirection(Qt::LeftToRight);
}

void FrameWindow::setTitle(const QString &title)
{
    setWindowTitle(title);
    m_titleText = title;
    update();
}

QString FrameWindow::title() const
{
    return m_titleText;
}

QRect FrameWindow::titleBarRect() const
{
    return m_bar->geometry();
}

void FrameWindow::placeChildren()
{
}

void FrameWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);

    // Body and border.
    painter.fillRect(rect(), theme::windowBorder());
    painter.fillRect(rect().adjusted(kBorder, kBorder, -kBorder, -kBorder),
                     theme::background());

    // The bar.
    const QRect bar = m_bar->geometry();
    painter.fillRect(bar, theme::windowTitlebar());

    // The three dots, left to right: minimise, maximise, close.
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::windowTitlebarDot());
    for (const QRect &dot : dotRects(bar))
        painter.drawRect(dot);

    // The title at the right end of the bar, drawn here so it cannot depend on
    // when the layout runs.
    const int titleLeft = kDotLeft + 3 * kDotSize + 2 * kDotGap + kDotGap;
    const QRect titleRect(bar.left() + titleLeft, bar.top(),
                          qMax(0, bar.width() - titleLeft - kDotLeft), bar.height());
    painter.setPen(QPen(theme::windowTitlebarTitle()));
    painter.setFont(theme::arabicFont(12));
    // Physical right, whatever the application's layout direction is: the bar
    // is laid out left to right so the dots keep the concept's order, and the
    // title follows the same rule.
    painter.setLayoutDirection(Qt::LeftToRight);
    const int textWidth = painter.fontMetrics().horizontalAdvance(m_titleText);
    const QRect textRect(bar.right() - kDotLeft - textWidth, bar.top(),
                         qMin(textWidth, titleRect.width()), bar.height());
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, m_titleText);
}

void FrameWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->pos();
    const QVector<QRect> dots = dotRects(m_bar->geometry());
    if (dots.at(0).adjusted(-6, -8, 6, 8).contains(pos)) {
        showMinimized();
        return;
    }
    if (dots.at(1).adjusted(-6, -8, 6, 8).contains(pos)) {
        toggleMaximised();
        return;
    }
    if (dots.at(2).adjusted(-6, -8, 6, 8).contains(pos)) {
        emit closeRequested();
        close();
        return;
    }
    if (m_bar->geometry().contains(pos)) {
        m_dragging = true;
        m_dragOffset = event->globalPosition().toPoint() - frameGeometry().topLeft();
        return;
    }
    QWidget::mousePressEvent(event);
}

void FrameWindow::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    move(event->globalPosition().toPoint() - m_dragOffset);
}

void FrameWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_dragging = false;
    QWidget::mouseReleaseEvent(event);
}

void FrameWindow::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_bar->geometry().contains(event->pos()))
        toggleMaximised();
    else
        QWidget::mouseDoubleClickEvent(event);
}

void FrameWindow::toggleMaximised()
{
    if (isMaximized())
        showNormal();
    else
        showMaximized();
}

} // namespace sakhr
