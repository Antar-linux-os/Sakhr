#include "desktop/desktopwindow.h"

#include <QPainter>
#include <QResizeEvent>

#include "core/assets.h"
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
    reloadWallpaper();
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
    reloadWallpaper();
}

void DesktopWindow::reloadWallpaper()
{
    const assets::Image picture = assets::wallpaper();
    if (picture.isNull()) {
        m_wallpaper = QPixmap();
        m_wallpaperBackground = theme::background();
        return;
    }
    // The emblem sits centred, a little over two thirds of the screen tall: a
    // mark on the desktop, not a picture stretched to fill it.
    const int side = qRound(height() * 0.72);
    m_wallpaper = picture.pixmap.scaled(side, side, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    m_wallpaperBackground = picture.background;
}

void DesktopWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), m_wallpaperBackground);

    if (m_wallpaper.isNull())
        return;
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    painter.drawPixmap((width() - m_wallpaper.width()) / 2,
                       (height() - m_wallpaper.height()) / 2,
                       m_wallpaper);
}

} // namespace sakhr
