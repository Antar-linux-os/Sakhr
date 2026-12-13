#pragma once

#include <QPixmap>
#include <QWidget>

namespace sakhr {

class IconColumn;

// The desktop itself: the background and the icon column on the right. In a
// session this is the layer-shell surface under the windows; here it is a
// frameless window kept at the bottom of the stack.
class DesktopWindow : public QWidget
{
    Q_OBJECT

public:
    explicit DesktopWindow(const QSize &size, QWidget *parent = nullptr);

    // Where the icon column starts, in this window's coordinates. The start
    // menu stops here so the six icons stay whole while it is open.
    QRect iconColumnRect() const;

    // Re-reads the wallpaper the person chose and repaints. The shell calls it
    // when the settings file changes, so a picture picked in Settings appears
    // without a logout.
    void refreshAppearance();

    // The tiles' rectangles in this window's coordinates, for the shell's state
    // line. See IconColumn::describeTiles.
    QString describeTiles() const;

signals:
    void iconActivated(const QString &label, const QString &command);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void placeColumn();
    // Tells the theme whether the picture behind the icons is light, so the
    // labels flip to dark ink on a white wallpaper instead of vanishing.
    void notePictureBrightness(const QPixmap &picture);
    void reloadWallpaper();

    IconColumn *m_column = nullptr;
    QPixmap m_wallpaper;
    QColor m_wallpaperBackground;
    // True when the pixmap is the person's own picture (cover-scaled) rather
    // than the emblem (centred at its own size).
    bool m_wallpaperOwn = false;
};

} // namespace sakhr
