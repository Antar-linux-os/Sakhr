#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "core/framewindow.h"
#include "core/packages.h"
#include "core/settingsstore.h"

class QLabel;
class QStackedWidget;
class QLineEdit;
class QPushButton;
class QVBoxLayout;
class QWidget;

namespace sakhr::store {

// apk's own words turned into a sentence a person can act on. Shared with the
// probe that runs against a real apk, so what the check reads is what the window
// would show.
QString plainApkError(const QString &error);

// The label the store's rows are built from, so the check renders the same
// widget the window shows rather than a copy of it.
QLabel *makeRowLabel(const QString &content);

// المتجر: a thin window over apk, wearing the shell's frame and the Settings
// app's sidebar and rows.
//
// Search is the way in and sits above everything; the categories are a second
// door, and a category or a search that finds nothing says so in words. Nothing
// changes the system without a confirmation that carries the numbers: the
// package, its version, its size, and the list of anything else apk would pull
// in. Every click ends with something on screen, and an install is only called
// done after the installed list says so.
class StoreWindow : public sakhr::FrameWindow
{
    Q_OBJECT
public:
    explicit StoreWindow(QWidget *parent = nullptr);

    // The two doors into the store, inside the window: the distro's own
    // programs first, then a search of everything apk has. The choice used to be
    // a toolkit dialog shown before this window existed.
    enum class Section { System, Search };
    Section section() const { return section_; }
    void showSection(Section section);
    // What the first section says above its rows: «برامج النظام», or the
    // category the person opened.
    QString sectionTitle() const;
    // The categories as rows, one per line, as the first section shows them.
    int categoryRowCount() const;
    // True when «برامج النظام» is the tab on the physical right. The strip's
    // order must not depend on which one is selected.
    bool systemTabOnTheRight() const;
    // "system WxH@x, search WxH@x" for the check that neither tab moves.
    QString tabGeometryForCheck() const;
    bool tabWidthsMatch() const;
    QString categoryRowText(int index) const;

    // ---- what the checks drive -------------------------------------------
    int categoryCount() const;
    QString categoryLabel(int index) const;
    void selectCategory(int index);
    void search(const QString &term);
    int resultCount() const;
    QString rowText(int index) const;
    QString statusText() const;
    // The count in its corner, kept while the read failure is on screen.
    QString countText() const;
    QString emptyText() const;
    // Whether the installed state was actually read. False means "I could not
    // ask", which is not the same as "nothing is installed", and the window
    // must not draw one as the other.
    bool installedStateKnown() const { return installedKnown_; }
    QString rowActionText(int index) const;
    bool rowActionEnabled(int index) const;
    QString retryButtonText() const;
    bool retryButtonVisible() const;
    void retryInstalledState();
    // The words the confirmation carries, built without showing a dialog.
    QString confirmSummary(int index) const;
    // Installs or removes the row, with the same path the buttons take. `ask`
    // is the confirmation; the checks pass false, and nothing else does.
    bool installRow(int index, bool ask = true);
    bool removeRow(int index, bool ask = true);
    // How many times the index was refreshed: opening the window must not do it.
    int refreshCount() const { return refreshes_; }
    void refreshIndex();

protected:
    // Coming back to the window is when another program's install shows up.
    bool event(QEvent *event) override;

private:
    void buildChrome();
    void showResults(const QVector<packages::Package> &list, const QString &emptyWords);
    void showCategories();
    void renderSystem();
    void setStatus(const QString &text);
    void clearInto(QVBoxLayout *into);
    void readInstalledState();
    void repaintRows();
    void renderRows(QVBoxLayout *into, const QVector<packages::Package> &list,
                    const QString &emptyWords);

    QLineEdit *search_ = nullptr;
    QStackedWidget *stack_ = nullptr;
    QPushButton *systemTab_ = nullptr;
    QPushButton *searchTab_ = nullptr;
    QPushButton *back_ = nullptr;
    QLabel *systemTitle_ = nullptr;
    QVBoxLayout *systemRows_ = nullptr;
    QVBoxLayout *searchRows_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *failure_ = nullptr;
    QLabel *updated_ = nullptr;
    QWidget *sidebar_ = nullptr;
    QPushButton *refresh_ = nullptr;
    QPushButton *retry_ = nullptr;

    // The person's own answers, from the one file every window reads, so the
    // store writes ٣ where the panel writes ٣ and 3 where it writes 3.
    sakhr::SettingsStore settings_;

    QVector<packages::Package> results_;
    QStringList installedNames_;
    bool installedKnown_ = false;
    QString emptyWords_;
    Section section_ = Section::System;
    int currentCategory_ = -1;
    int refreshes_ = 0;
};

} // namespace sakhr::store
