#pragma once

#include <QVector>
#include <QWidget>

#include "core/recentfiles.h"
#include "startmenu/appcatalog.h"

class QLabel;
class QPushButton;
class QLineEdit;
class QListWidget;
class QVBoxLayout;

namespace sakhr {

class SettingsStore;

enum class PowerAction {
    Shutdown,
    Reboot,
    Lock,
};

// The start menu: the search box, "all applications", the recent files and the
// tools rows, and the three session buttons. It is a popup above the panel, so
// clicking anywhere else closes it without the panel having to watch for it.
class StartMenu : public QWidget
{
    Q_OBJECT

public:
    explicit StartMenu(SettingsStore *settings, QWidget *parent = nullptr);

    // Places the menu above the panel's start button and shows it. `rightEdge`
    // is the furthest right the menu may reach, in global coordinates: the
    // caller passes the icon column's left edge so the menu never covers it.
    void popUp(const QRect &panelGeometry, int rightEdge, bool animated = true);

    // Capture mode keeps the menu out of the popup grab, so a screenshot can
    // hold it open while the shell composes the frame.
    void setCaptureMode(bool on);

    void focusSearch();

    // The menu is a Qt::Popup, and Qt closes a popup on events the shell does not
    // choose. Its show and hide events are logged so the log says which one
    // closed it instead of leaving "it did not open" as the only trace.
    bool event(QEvent *event) override;

    // A lock on a system with no password is not a lock: Enter opens it. When the
    // live session has no password the button says so and is off, rather than
    // offering a control that protects nothing.
    void setLockAvailable(bool available, const QString &reason);

    // How many rows the search is showing: the state query reports it so the
    // probe can tell "filtered" from "still showing everything".
    int resultCount() const;

    // How many recent files the machine's own list has, so the state query can
    // say whether the row is offering anything.
    int recentCount() const;

    // Where the recent row and the first recent file are on the screen, so a
    // probe clicks what the menu drew instead of arithmetic of its own. Empty
    // when the menu is closed or the results are not showing files.
    QString recentGeometry() const;

    // Where the "كل التطبيقات" row is on the screen. The probe used to click a
    // point typed from a frame, which is a test of that number rather than of the
    // menu: when the row moved, the click landed on whatever was there and the run
    // reported that the list had not opened. The row says where it is, and the
    // probe clicks the row that was drawn.
    QString allAppsGeometry() const;

signals:
    void powerActionRequested(PowerAction action);
    void appActivated(const QString &id);
    // A recent file was picked: the shell opens it with the machine's own
    // handler. The menu never runs the file itself.
    void fileRequested(const QString &path);
    // Anything the menu cannot do yet says so on the screen instead of looking
    // alive: the shell puts these words in its notice.
    void noticeRequested(const QString &title, const QString &body);

protected:
    // The menu is a popup, so it takes the keyboard while it is open: the
    // Windows key reaches us, not the window manager, and it has to close the
    // menu the way Windows does.
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildUi();
    void refreshStyle();
    void applyFilter(const QString &text);
    void activateRow(int row);
    void showAllApps();
    void showRecentFiles();
    void refreshRecentRow();
    void setRowsVisible(bool visible);
    // Sizes the program list to a whole number of its own rows and turns its
    // scrollbar on when there are more rows than fit: a list cut mid-row is a
    // program nobody can reach.
    void fitResults();
    // Keeps the menu sitting on the panel after its height changes.
    void reanchor();

    SettingsStore *m_settings = nullptr;
    QWidget *m_body = nullptr;
    QLineEdit *m_search = nullptr;
    QListWidget *m_results = nullptr;
    QLabel *m_empty = nullptr;
    QVBoxLayout *m_rowsLayout = nullptr;
    QVector<AppEntry> m_apps;
    QPushButton *m_lockButton = nullptr;
    int m_panelTop = 0;
    int m_rightEdge = 0;
    QWidget *m_recentRow = nullptr;
    QWidget *m_allAppsRow = nullptr;
    QVector<RecentFile> m_recent;
    bool m_resultsAreFiles = false;
};

} // namespace sakhr
