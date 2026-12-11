#include "desktop/desktopwindow.h"

#include <QPainter>
#include <QResizeEvent>

#include "core/theme.h"
#include "desktop/iconcolumn.h"

namespace sakhr {
namespace {

constexpr int kColumnWidth = 66;
constexpr int kColumnRightMargin = 8;
constexpr int kColumnTopMargin = 24;
constexpr int kPanelReserve = 60;

} // namespace

DesktopWindow::DesktopWindow(const QSize &size, QWidget *parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::Window | Qt::WindowStaysOnBottomHint)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    setLayoutDirection(Qt::RightToLeft);
    resize(size);

    m_column = new IconColumn(this);
    connect(m_column, &IconColumn::iconActivated, this, &DesktopWindow::iconActivated);
    placeColumn();
}

QRect DesktopWindow::iconColumnRect() const
{
    return m_column->geometry();
}

void DesktopWindow::placeColumn()
{
    const int height = qMax(0, this->height() - kPanelReserve);
    m_column->setGeometry(width() - kColumnWidth - kColumnRightMargin, kColumnTopMargin,
                          kColumnWidth, height - kColumnTopMargin);
}

void DesktopWindow::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    placeColumn();
}

void DesktopWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), theme::background());
}

} // namespace sakhr
