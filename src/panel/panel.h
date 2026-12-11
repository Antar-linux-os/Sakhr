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

    // Re-reads the pinned keys now, so a button pinned from the bar itself
    // appears before the menu is gone instead of on the next tick.
    void refreshPinned();

signals:
    void startButtonClicked();
    void quickSettingsRequested();
    void calendarRequested();
    // The network mark opens the Settings app's own network page: one source of
    // truth for what the network is doing.
    void networkRequested();
    void pinnedRequested(const QString &command);
    // Pin the window's program to the bar: the command it is known by, which is
    // its own class, and the shell resolves it the way it resolves any command.
    void pinRequested(const QString &command);
    // Anything the bar cannot do yet says so on the screen.
    void noticeRequested(const QString &title, const QString &body);

protected:
    bool event(QEvent *event) override;
    void paintEvent(QPaintEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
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

    // The two buttons between the start button and the task area, from the
    // token's 32x34, and the commands they run.
    QVector<QRectF> pinnedRects() const;
    QVector<QString> pinnedCommands() const;

    SettingsStore *m_settings = nullptr;
    QTimer *m_clockTimer = nullptr;
    QTimer *m_windowTimer = nullptr;
    QTimer *m_trayTimer = nullptr;
    QVector<WindowInfo> m_windows;
    bool m_windowsAvailable = false;
    int m_hoveredTask = -1;
    int m_hoveredPinned = -1;
    QVector<QString> m_pinned;
    TrayState m_tray;
    QPixmap m_emblem;
};

} // namespace sakhr
