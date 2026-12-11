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

signals:
    void iconActivated(const QString &label, const QString &command);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void placeColumn();
    void reloadWallpaper();

    IconColumn *m_column = nullptr;
    QPixmap m_wallpaper;
    QColor m_wallpaperBackground;
};

} // namespace sakhr
