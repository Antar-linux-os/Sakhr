#pragma once

#include <QVector>
#include <QWidget>

#include "core/recentfiles.h"
#include "startmenu/appcatalog.h"

class QLabel;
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

    SettingsStore *m_settings = nullptr;
    QWidget *m_body = nullptr;
    QLineEdit *m_search = nullptr;
    QListWidget *m_results = nullptr;
    QLabel *m_empty = nullptr;
    QVBoxLayout *m_rowsLayout = nullptr;
    QVector<AppEntry> m_apps;
    QWidget *m_recentRow = nullptr;
    QVector<RecentFile> m_recent;
    bool m_resultsAreFiles = false;
};

} // namespace sakhr
