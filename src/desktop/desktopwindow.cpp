#include "desktop/desktopwindow.h"

#include <QPainter>
#include <QResizeEvent>

#include "core/assets.h"
#include "core/settingsstore.h"
#include "core/theme.h"
#include "desktop/iconcolumn.h"

namespace sakhr {
namespace {

// The column is as wide as the tile it holds. At 66 the 124-pixel tile was cut
// by the column's own right edge (1206+66=1272): the tile's box and its label are
// drawn from the column's left, so everything past 1272 was clipped - the frame
// showed «حذوفات» where the tile is supposed to read «سلة المحذوفات». The right
// edge stays where it was; the column grows to the left.
constexpr int kColumnWidth = 124;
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

void DesktopWindow::notePictureBrightness(const QPixmap &picture)
{
    if (picture.isNull()) {
        theme::setDesktopBackgroundIsLight(false);
        return;
    }
    // Eight by eight is enough to tell a white picture from the emblem's black
    // field, and it costs nothing on a resize.
    const QImage small = picture.toImage().scaled(8, 8, Qt::IgnoreAspectRatio,
                                                  Qt::SmoothTransformation);
    double sum = 0;
    int counted = 0;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const QColor pixel = small.pixelColor(x, y);
            // The eye weights green most; this is the usual luma.
            sum += (0.299 * pixel.red() + 0.587 * pixel.green() + 0.114 * pixel.blue()) / 255.0;
            ++counted;
        }
    }
    const double average = counted > 0 ? sum / counted : 0.0;
    theme::setDesktopBackgroundIsLight(average > 0.6);
}

QString DesktopWindow::describeTiles() const
{
    if (!m_column)
        return QString();
    // The column is placed inside the desktop, so its own coordinates are
    // relative to it: the offsets are added here, once, instead of in every
    // reader.
    const QPoint origin = m_column->pos();
    QStringList parts;
    for (const QString &part : m_column->describeTiles().split(QLatin1Char(' '))) {
        const int equals = part.indexOf(QLatin1Char('='));
        if (equals <= 0)
            continue;
        const QStringList numbers = part.mid(equals + 1).split(QLatin1Char(','));
        if (numbers.size() != 4)
            continue;
        parts.append(QStringLiteral("%1=%2,%3,%4,%5")
                         .arg(part.left(equals))
                         .arg(numbers.at(0).toInt() + origin.x())
                         .arg(numbers.at(1).toInt() + origin.y())
                         .arg(numbers.at(2))
                         .arg(numbers.at(3)));
    }
    return parts.join(QLatin1Char(' '));
}

void DesktopWindow::refreshAppearance()
{
    reloadWallpaper();
    update();
    // The tiles are children with their own paint events, and the light-picture
    // flag changes their ink: a parent update alone would leave them in the old
    // colour until something else redrew them.
    for (QWidget *child : findChildren<QWidget *>())
        child->update();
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
    // A picture of the person's own, if they have chosen one and it is still
    // where they left it. It fills the screen the way Windows 10's "Fill" does:
    // scaled until it covers, cropped evenly, no letterbox. The emblem stays
    // centred at its own size, which is what the concept draws.
    SettingsStore store;
    const QString chosen = store.wallpaperPath();
    if (!chosen.isEmpty()) {
        QPixmap own(chosen);
        if (!own.isNull()) {
            const QPixmap filled = own.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                              Qt::SmoothTransformation);
            m_wallpaper = filled;
            m_wallpaperBackground = QColor(0, 0, 0);
            notePictureBrightness(filled);
            // The desktop paints the picture at the window's own top-left after
            // the background, so a cover-scaled picture needs no offset of its
            // own: it is never smaller than the window.
            m_wallpaperOwn = true;
            return;
        }
        // The file is gone or unreadable: fall through to the emblem rather than
        // paint a black screen, which reads as a broken desktop.
    }
    // The background this edition ships, when the person has not chosen one. The
    // image names it in a file of its own, so replacing that background does not
    // mean editing this line. The emblem below stays the fallback for a missing or
    // unreadable file, which is the case it is for.
    const QString shipped = assets::defaultWallpaperPath();
    if (!shipped.isEmpty()) {
        QPixmap shippedPicture(shipped);
        if (!shippedPicture.isNull()) {
            m_wallpaper = shippedPicture.scaled(size(), Qt::KeepAspectRatioByExpanding,
                                                Qt::SmoothTransformation);
            m_wallpaperBackground = QColor(0, 0, 0);
            notePictureBrightness(m_wallpaper);
            m_wallpaperOwn = true;
            return;
        }
    }
    m_wallpaperOwn = false;
    const assets::Image picture = assets::wallpaper();
    notePictureBrightness(picture.pixmap);
    if (picture.isNull()) {
        m_wallpaper = QPixmap();
        m_wallpaperBackground = theme::background();
        return;
    }
    // Tokens: wallpaper-emblem-size 700x700, one copy, centred, full opacity,
    // the artwork's own grey on its own black field.
    const int side = 700;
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
    // Centred: the emblem at its own size, a picture of the person's own
    // already covering the window, so the same line draws both.
    painter.drawPixmap((width() - m_wallpaper.width()) / 2,
                       (height() - m_wallpaper.height()) / 2,
                       m_wallpaper);
}

} // namespace sakhr
