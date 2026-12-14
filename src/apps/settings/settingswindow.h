#pragma once

#include <QVector>
#include <QWidget>

#include "core/framewindow.h"
#include "core/glyphs.h"

class QStackedWidget;

namespace sakhr {
class SettingsStore;
}

namespace sakhr::ui {
class TitleBar;
}

namespace sakhr::settings {

class AboutPage;
class AccountPage;
class AppearancePage;
class ColoursPage;
class GeneralPage;
class NetworkPage;
class PanelPage;
class ScreenPage;
class ShortcutsPage;

// The concept's window: the three-dot title bar, the category list on the right
// (عام، المظهر، الشاشة، الشبكة، الحساب) and the content pane on the left. The
// list is drawn by hand so the rows are the concept's 26px with the icon at 14,
// the same as the file manager's sidebar.
class CategoryList : public QWidget
{
    Q_OBJECT
public:
    explicit CategoryList(QWidget *parent = nullptr);

    void setCurrentIndex(int index);
    int currentIndex() const { return current_; }
    int count() const;
    QString label(int index) const;

Q_SIGNALS:
    void activated(int index);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    struct Row
    {
        QString label;
        sakhr::Glyph glyph;
        int top = 0;
        int height = 0;
        bool separated = false;
        bool logo = false;   // عن صخر wears the interface's own mark, not a glyph
    };

    int rowAt(const QPoint &pos) const;

    QVector<Row> rows_;
    int current_ = 0;
    int hovered_ = -1;
};

class SettingsWindow : public sakhr::FrameWindow
{
    Q_OBJECT
public:
    explicit SettingsWindow(QWidget *parent = nullptr);

    void showCategory(int index);
    // Rebuilds the page stack in the current theme. See the constructor.
    void rebuildPages();
    int categoryCount() const;
    QString categoryLabel(int index) const;
    QString pageTitle() const;
    // What the title bar actually reads.
    QString windowTitleText() const;
    // The page the list's row opens, for the checks.
    QWidget *pageAt(int index) const;

    // The store the window writes: the checks use this one, not a second copy,
    // so what they see is what the panel would see.
    sakhr::SettingsStore *store() const { return store_; }
    AppearancePage *appearancePage() const { return appearance_; }
    ColoursPage *coloursPage() const { return colours_; }
    GeneralPage *generalPage() const { return general_; }
    AboutPage *aboutPage() const { return about_; }
    ShortcutsPage *shortcutsPage() const { return shortcuts_; }
    ScreenPage *screenPage() const { return screen_; }
    NetworkPage *networkPage() const { return network_; }
    PanelPage *panelPage() const { return panel_; }
    AccountPage *accountPage() const { return account_; }

private:
    void buildCategories();

    sakhr::SettingsStore *store_ = nullptr;
    CategoryList *categories_ = nullptr;
    QStackedWidget *pages_ = nullptr;
    AppearancePage *appearance_ = nullptr;
    ColoursPage *colours_ = nullptr;
    GeneralPage *general_ = nullptr;
    AboutPage *about_ = nullptr;
    ShortcutsPage *shortcuts_ = nullptr;
    ScreenPage *screen_ = nullptr;
    NetworkPage *network_ = nullptr;
    PanelPage *panel_ = nullptr;
    AccountPage *account_ = nullptr;
    QString pageTitle_;
};

} // namespace sakhr::settings
