#pragma once

#include <QPixmap>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

#include "core/systemstate.h"
#include "core/windowlist.h"

class QTimer;

namespace sakhr {

class SettingsStore;

// The bottom panel: the clock and date, the running-window button, the tray and
// the start button. It draws itself so the same strip looks the same on every
// distro, and it owns no behaviour beyond what a click means.
class Panel : public QWidget
{
    Q_OBJECT

public:
    explicit Panel(SettingsStore *settings, QWidget *parent = nullptr);

    QSize sizeHint() const override;

    // What the bar is showing, for the shell's state query and the probe:
    // "tasks=2 active=0 rects=44,120;170,120".
    QString describe() const;

signals:
    void startButtonClicked();
    void quickSettingsRequested();
    void calendarRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    QString clockText() const;
    QString dateText() const;

    // One button per open window, laid out from the start button leftwards.
    QVector<QRectF> taskRects() const;
    void refreshWindows();

    // The tray: two marks, the clock's neighbour. Their rects are kept in one
    // place so the paint and the click agree.
    QVector<QRectF> trayRects() const;
    void refreshTray();

    SettingsStore *m_settings = nullptr;
    QTimer *m_clockTimer = nullptr;
    QTimer *m_windowTimer = nullptr;
    QTimer *m_trayTimer = nullptr;
    QVector<WindowInfo> m_windows;
    bool m_windowsAvailable = false;
    int m_hoveredTask = -1;
    TrayState m_tray;
    QPixmap m_emblem;
};

} // namespace sakhr
