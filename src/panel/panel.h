#pragma once

#include <QPixmap>
#include <QString>
#include <QWidget>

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

signals:
    void startButtonClicked();
    void quickSettingsRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QString clockText() const;
    QString dateText() const;

    SettingsStore *m_settings = nullptr;
    QTimer *m_clockTimer = nullptr;
    QPixmap m_emblem;
};

} // namespace sakhr
