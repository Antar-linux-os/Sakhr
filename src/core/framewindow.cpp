#include "core/framewindow.h"

#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

#include "core/theme.h"

namespace sakhr {
namespace {

// docs/design-tokens.md: titlebar-height 34, titlebar-border-bottom #b8bcc1.
constexpr int kBarHeight = 34;
constexpr int kBorder = 1;
constexpr int kDotSize = 9;
constexpr int kDotGap = 12;
constexpr int kDotLeft = 10;
constexpr int kResizeMargin = 6;
constexpr int kMinimumWidth = 240;
constexpr int kMinimumHeight = 180;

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

// Which control sits in which of the three boxes, left to right. The window manager puts
// close at the outer edge for a right-to-left reader and at the inner edge otherwise, and a
// window that draws its own bar has to agree with it: the store and the terminal were
// mirroring each other the moment the caption order changed.
enum class Control { Minimise, Maximise, Close };

QVector<Control> controlsInOrder()
{
    if (theme::readsRightToLeft())
        return {Control::Close, Control::Maximise, Control::Minimise};
    return {Control::Minimise, Control::Maximise, Control::Close};
}

// The three marks, drawn the way the window manager's theme draws them
// (data/themes/Sakhr/openbox-3/iconify.xbm, max.xbm, close.xbm): a line, a box
// and a cross, five pixels across, inset two from each edge of a nine-pixel
// box. The bar was three identical grey squares, which is a bar nobody can
// read; a window that draws its own frame has to wear the same marks as every
// window the window manager draws, or the desktop has two languages.
void paintControl(QPainter &painter, const QRect &box, int index, const QColor &ink)
{
    const int x = box.left() + 2;
    const int y = box.top() + 2;
    painter.setBrush(ink);
    painter.setPen(Qt::NoPen);
    switch (index) {
    case 0: // minimise: the line the theme draws on the seventh row of nine
        painter.drawRect(QRect(x, box.top() + 6, 5, 1));
        break;
    case 1: // maximise: a five-pixel outline
        painter.drawRect(QRect(x, y, 5, 1));
        painter.drawRect(QRect(x, y + 4, 5, 1));
        painter.drawRect(QRect(x, y, 1, 5));
        painter.drawRect(QRect(x + 4, y, 1, 5));
        break;
    default: // close: the cross, corner to corner
        painter.setPen(QPen(ink, 1));
        painter.drawLine(x, y, x + 4, y + 4);
        painter.drawLine(x + 4, y, x, y + 4);
        break;
    }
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
    setMinimumSize(kMinimumWidth, kMinimumHeight);
    setMouseTracking(true);

    m_bar = new QWidget(this);
    m_bar->setFixedHeight(kBarHeight);
    m_titleText = title;

    m_content = new QWidget(this);
    m_content->setMouseTracking(true);
    m_content->installEventFilter(this);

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

    // The bar, with the hairline the token asks for along its bottom edge: the
    // line belongs to the frame, so an application never draws its own to
    // imitate the shell.
    const QRect bar = m_bar->geometry();
    painter.fillRect(bar, theme::windowTitlebar());
    painter.fillRect(QRect(bar.left(), bar.bottom(), bar.width(), kBorder),
                     theme::windowTitlebarBorderBottom());

    // The three controls, left to right: minimise, maximise, close, as the same
    // glyphs the window manager draws. The boxes stay the hit areas they were.
    const QVector<QRect> boxes = dotRects(bar);
    const QVector<Control> order = controlsInOrder();
    for (int i = 0; i < boxes.size() && i < order.size(); ++i)
        paintControl(painter, boxes.at(i), static_cast<int>(order.at(i)),
                     theme::windowTitlebarDot());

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

Qt::Edges FrameWindow::edgesAt(const QPoint &pos) const
{
    Qt::Edges edges;
    if (pos.x() <= kResizeMargin)
        edges |= Qt::LeftEdge;
    if (pos.x() >= width() - kResizeMargin)
        edges |= Qt::RightEdge;
    if (pos.y() <= kResizeMargin)
        edges |= Qt::TopEdge;
    if (pos.y() >= height() - kResizeMargin)
        edges |= Qt::BottomEdge;
    return edges;
}

void FrameWindow::updateResizeCursor(const QPoint &pos)
{
    const Qt::Edges edges = edgesAt(pos);
    if ((edges & Qt::LeftEdge && edges & Qt::TopEdge)
        || (edges & Qt::RightEdge && edges & Qt::BottomEdge)) {
        setCursor(Qt::SizeFDiagCursor);
    } else if ((edges & Qt::RightEdge && edges & Qt::TopEdge)
               || (edges & Qt::LeftEdge && edges & Qt::BottomEdge)) {
        setCursor(Qt::SizeBDiagCursor);
    } else if (edges & (Qt::LeftEdge | Qt::RightEdge)) {
        setCursor(Qt::SizeHorCursor);
    } else if (edges & (Qt::TopEdge | Qt::BottomEdge)) {
        setCursor(Qt::SizeVerCursor);
    } else {
        unsetCursor();
    }
}

bool FrameWindow::handleResizeEvent(QMouseEvent *event, const QPoint &pos)
{
    const Qt::Edges edges = edgesAt(pos);
    if (edges == Qt::Edges()) {
        if (m_resizing && event->type() == QEvent::MouseButtonRelease) {
            m_resizing = false;
            return true;
        }
        return false;
    }

    if (event->type() == QEvent::MouseButtonPress && event->button() == Qt::LeftButton) {
        m_resizing = true;
        m_resizeEdges = edges;
        m_resizeStart = event->globalPosition().toPoint();
        m_resizeGeometry = geometry();
        return true;
    }
    if (event->type() == QEvent::MouseMove && m_resizing) {
        const QPoint delta = event->globalPosition().toPoint() - m_resizeStart;
        QRect next = m_resizeGeometry;
        if (m_resizeEdges & Qt::LeftEdge)
            next.setLeft(next.left() + delta.x());
        if (m_resizeEdges & Qt::RightEdge)
            next.setRight(next.right() + delta.x());
        if (m_resizeEdges & Qt::TopEdge)
            next.setTop(next.top() + delta.y());
        if (m_resizeEdges & Qt::BottomEdge)
            next.setBottom(next.bottom() + delta.y());
        if (next.width() >= minimumWidth() && next.height() >= minimumHeight())
            setGeometry(next);
        return true;
    }
    if (event->type() == QEvent::MouseButtonRelease) {
        m_resizing = false;
        return true;
    }
    updateResizeCursor(pos);
    return false;
}

bool FrameWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != m_content)
        return QWidget::eventFilter(watched, event);

    if (event->type() != QEvent::MouseMove && event->type() != QEvent::MouseButtonPress
        && event->type() != QEvent::MouseButtonRelease)
        return QWidget::eventFilter(watched, event);

    auto *mouse = static_cast<QMouseEvent *>(event);
    const QPoint pos = mapFromGlobal(mouse->globalPosition().toPoint());
    return handleResizeEvent(mouse, pos) ? true : QWidget::eventFilter(watched, event);
}

void FrameWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const QPoint pos = event->pos();
    if (edgesAt(pos) != Qt::Edges() && !m_bar->geometry().contains(pos)) {
        m_resizing = true;
        m_resizeEdges = edgesAt(pos);
        m_resizeStart = event->globalPosition().toPoint();
        m_resizeGeometry = geometry();
        return;
    }
    const QVector<QRect> dots = dotRects(m_bar->geometry());
    const QVector<Control> order = controlsInOrder();
    for (int i = 0; i < dots.size() && i < order.size(); ++i) {
        if (!dots.at(i).adjusted(-6, -8, 6, 8).contains(pos))
            continue;
        switch (order.at(i)) {
        case Control::Minimise:
            showMinimized();
            break;
        case Control::Maximise:
            toggleMaximised();
            break;
        case Control::Close:
            emit closeRequested();
            close();
            break;
        }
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
        updateResizeCursor(event->pos());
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
