#pragma once

#include <QPalette>
#include <QString>
#include <QTabBar>
#include <QVector>
#include <QWidget>

#include "core/glyphs.h"

class QApplication;
class QLineEdit;
class QToolButton;

namespace sakhr::fm {

// The window is the concept's light grey, so the whole application runs on a
// light palette: the engine's own dialogs (properties, conflicts, progress)
// then come out readable instead of inheriting the shell's dark one.
QPalette lightPalette();
void applyLightDefaults(QApplication &app);

// The concept's title bar: 34px of light grey, three 9x9 dots at the trailing
// end (left, in RTL), and the title against the leading end. The dots are
// painted rather than built from buttons so they are exactly the concept's
// 9x9, 5 apart, and their order is the shell's own frame order: minimise,
// maximise, close from left to right (data/themes/Sakhr/openbox-3/themerc).
class TitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit TitleBar(const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &title);

Q_SIGNALS:
    void minimizeClicked();
    void maximizeClicked();
    void closeClicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QRect dotRect(int index) const;
    int dotAt(const QPoint &pos) const;

    QString title_;
    QPoint dragOffset_;
    bool dragging_ = false;
};

// The toolbar row: back and forward at the leading end, the path field filling
// the middle, the search field at 130px, and the menu button at the trailing
// end. That is the concept's order, right to left.
class NavigationBar : public QWidget
{
    Q_OBJECT
public:
    explicit NavigationBar(QWidget *parent = nullptr);

    void setPathText(const QString &text);
    void setHistoryEnabled(bool back, bool forward);
    void setSearchText(const QString &text);
    QString searchText() const;

    void focusSearch();
    void focusPath();

    QLineEdit *pathEdit() const { return path_; }
    QLineEdit *searchEdit() const { return search_; }

Q_SIGNALS:
    void backClicked();
    void forwardClicked();
    void menuClicked();
    void pathEntered(const QString &text);
    void searchChanged(const QString &text);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QToolButton *back_ = nullptr;
    QToolButton *forward_ = nullptr;
    QToolButton *menu_ = nullptr;
    QLineEdit *path_ = nullptr;
    QLineEdit *search_ = nullptr;
};

// One device in the sidebar. A device that is not mounted has no path yet: it
// is mounted when it is clicked.
struct DeviceEntry
{
    QString label;
    QString path;
    bool mounted = true;
};

// The tab strip. It is a QTabBar so the moving, the scrolling and the eliding
// are Qt's, but the close button is ours: the widget style draws a red cross
// and red appears nowhere in the design. Ours is the same stroke cross as every
// other mark, muted, and it shows on the tab in front or under the pointer.
class TabBar : public QTabBar
{
    Q_OBJECT
public:
    explicit TabBar(QWidget *parent = nullptr);

    void setCurrentTab(int index);

protected:
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    void syncButtons();
    void updateVisibility();

    QVector<QToolButton *> buttons_;
    int current_ = 0;
    int hovered_ = -1;
};

// The light surface the grid sits on. It is a widget of its own so the window's
// rounded bottom corner is painted under the list rather than by the list: a
// QListView paints into its viewport, and cannot paint the window's frame.
class GridArea : public QWidget
{
    Q_OBJECT
public:
    explicit GridArea(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

// One place in the sidebar: a heading row, or a row that opens a folder.
struct SidebarRow
{
    enum Kind { Heading, Place };
    Kind kind = Place;
    QString label;
    sakhr::Glyph glyph = sakhr::Glyph::Folder;
    QString path;
    int top = 0;
    int height = 0;
};

// الأماكن and الأجهزة, painted by hand so the rows are the concept's 26px with
// the icon at 14 and the label at 12. The list is the shell's, not the engine's:
// the concept names seven places and one device, in that order, in Arabic.
class Sidebar : public QWidget
{
    Q_OBJECT
public:
    explicit Sidebar(QWidget *parent = nullptr);

    // Highlights the place the window is in, or the place that contains it.
    void setCurrentPath(const QString &path);

    QVector<SidebarRow> rows() const { return rows_; }
    int placeCount() const;

    // The devices are the engine's: every mount the volume monitor reports,
    // plus the local disk. The window rebuilds this list when a mount comes or
    // goes.
    void setDevices(const QVector<DeviceEntry> &devices);
    int deviceCount() const;
    QString devicePath(int index) const;

Q_SIGNALS:
    void placeActivated(const QString &path);
    void deviceActivated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;
    // The places and the devices do not always fit: on a short window the last
    // device row was painted past the window's edge and cut mid-word. The list
    // scrolls inside the sidebar instead, which is what a list does.
    void wheelEvent(QWheelEvent *event) override;
    QSize sizeHint() const override;

private:
    struct Place
    {
        QString label;
        sakhr::Glyph glyph;
        QString path;
    };

    int rowAt(const QPoint &pos) const;
    void layoutRows();
    void clampScroll();

    int m_scroll = 0;
    int m_contentHeight = 0;

    QVector<Place> places_;
    QVector<DeviceEntry> devices_;
    QVector<SidebarRow> rows_;
    int current_ = -1;
    int hovered_ = -1;
};

} // namespace sakhr::fm
