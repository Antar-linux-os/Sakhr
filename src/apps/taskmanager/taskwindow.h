#pragma once

#include <QString>
#include <QVector>

#include "core/framewindow.h"
#include "core/processes.h"
#include "core/settingsstore.h"

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace sakhr::taskmanager {

// مدير المهام: what is running on this machine, read from /proc.
//
// The rule it lives by: a column that cannot be filled honestly is absent or says
// why, never zero. Memory /proc will not report reads «مش معروف», a process with
// no second sample yet has no percentage rather than 0%, and a value that
// disappeared between two reads is gone rather than shown as idle.
class TaskWindow : public sakhr::FrameWindow
{
    Q_OBJECT
public:
    explicit TaskWindow(QWidget *parent = nullptr);

    // ---- what the checks drive -------------------------------------------
    // Read a different /proc, so a check can hand it a fixture instead of the
    // machine it happens to run on.
    void setProcRoot(const QString &root);
    QString procRoot() const { return procRoot_; }
    // One reading of the machine, as the timer does it. Returns the number of
    // rows it drew.
    int refresh();
    int rowCount() const;
    // The columns as a person reads them, right to left.
    QString headerText() const;
    // One row, as the window draws it: the process, its memory, its processor.
    QString rowText(int index) const;
    QString statusText() const;
    // The words the confirmation carries, built without showing a dialog.
    QString confirmText(int index) const;
    // Ends the row's process. `ask` is the confirmation; the checks pass false.
    bool endRow(int index, bool ask = true);
    int sampleCount() const { return samples_; }
    // Draw the confirmation over the rows without waiting on a modal loop, so a
    // frame can show the words a person is asked before a process ends.
    void previewConfirm(int index);
    // The card the confirmation shows, built without waiting on a dialog.
    QWidget *confirmCard(int index);

private:
    void buildChrome();
    void renderRows();
    void setStatus(const QString &text);
    void clearRows();
    QString memoryText(qint64 bytes) const;
    QString cpuText(double percent) const;

    QString procRoot_ = QStringLiteral("/proc");
    sakhr::SettingsStore settings_;

    processes::Snapshot previous_;
    QVector<processes::Process> rows_;
    int samples_ = 0;

    QVBoxLayout *list_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *headProcess_ = nullptr;
    QLabel *headMemory_ = nullptr;
    QLabel *headCpu_ = nullptr;
};

} // namespace sakhr::taskmanager
