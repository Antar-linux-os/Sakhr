#pragma once

#include <QWidget>

#include <QVector>

#include "processlist.h"

class QLabel;
class QListWidget;
class QTimer;

namespace sakhr {

// The window Ctrl+Shift+Esc opens: what is running, what it costs, and one way
// to stop it. The shell's greys and the shell's font, because it is part of the
// same interface and not a system tool that happens to be nearby.
class TaskWindow : public QWidget
{
    Q_OBJECT

public:
    explicit TaskWindow(QWidget *parent = nullptr);

    // How many processes the window is showing: the state query reports it, so a
    // probe can tell "refreshing" from "empty".
    int rowCount() const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void refresh();
    void endSelected();

    ProcessList m_processes;
    QVector<ProcessInfo> m_rows;
    QListWidget *m_list = nullptr;
    QLabel *m_summary = nullptr;
    QTimer *m_timer = nullptr;
};

} // namespace sakhr
