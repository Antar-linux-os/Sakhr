#pragma once

#include <QPixmap>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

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

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QString clockText() const;
    QString dateText() const;

    // One button per open window, laid out from the start button leftwards.
    QVector<QRectF> taskRects() const;
    void refreshWindows();

    SettingsStore *m_settings = nullptr;
    QTimer *m_clockTimer = nullptr;
    QTimer *m_windowTimer = nullptr;
    QVector<WindowInfo> m_windows;
    QPixmap m_emblem;
};

} // namespace sakhr
