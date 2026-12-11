#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include "core/framewindow.h"
#include "core/packages.h"

class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;
class QWidget;

namespace sakhr::store {

// apk's own words turned into a sentence a person can act on. Shared with the
// probe that runs against a real apk, so what the check reads is what the window
// would show.
QString plainApkError(const QString &error);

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

    // ---- what the checks drive -------------------------------------------
    int categoryCount() const;
    QString categoryLabel(int index) const;
    void selectCategory(int index);
    void search(const QString &term);
    int resultCount() const;
    QString rowText(int index) const;
    QString statusText() const;
    QString emptyText() const;
    // The words the confirmation carries, built without showing a dialog.
    QString confirmSummary(int index) const;
    // Installs or removes the row, with the same path the buttons take. `ask`
    // is the confirmation; the checks pass false, and nothing else does.
    bool installRow(int index, bool ask = true);
    bool removeRow(int index, bool ask = true);
    // How many times the index was refreshed: opening the window must not do it.
    int refreshCount() const { return refreshes_; }
    void refreshIndex();

private:
    void buildChrome();
    void showResults(const QVector<packages::Package> &list, const QString &emptyWords);
    void setStatus(const QString &text);
    void clearRows();
    void renderRows();

    QLineEdit *search_ = nullptr;
    QVBoxLayout *rows_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *updated_ = nullptr;
    QWidget *sidebar_ = nullptr;
    QPushButton *refresh_ = nullptr;

    QVector<packages::Package> results_;
    QStringList installedNames_;
    QString emptyWords_;
    int currentCategory_ = -1;
    int refreshes_ = 0;
};

} // namespace sakhr::store
