#pragma once

#include <QPoint>
#include <QWidget>

class QLabel;

namespace sakhr {

// Our own window frame, for our own applications only.
//
// The compositor keeps decorating everything else (openbox and labwc both read
// data/themes/Sakhr), but our windows carry this instead: the light bar, the
// three dots at the left in the order the concept draws them (minimise,
// maximise, close, left to right, never mirrored for RTL), and the title at the
// right. The window asks the window manager for no decoration at all, so there
// is one bar and it is ours.
class FrameWindow : public QWidget
{
    Q_OBJECT

public:
    explicit FrameWindow(const QString &title, QWidget *parent = nullptr);

    // The widget the application fills. It sits under the bar, inside the
    // window's border.
    QWidget *contentArea() const { return m_content; }

    void setTitle(const QString &title);
    QString title() const;

    // Geometry of the bar, in this window's coordinates. The probe uses it to
    // know where the three dots have to be.
    QRect titleBarRect() const;

signals:
    void closeRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    void toggleMaximised();
    void placeChildren();

    QWidget *m_bar = nullptr;
    QLabel *m_title = nullptr;
    QWidget *m_content = nullptr;
    QPoint m_dragOffset;
    bool m_dragging = false;
};

} // namespace sakhr
