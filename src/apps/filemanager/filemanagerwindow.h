#pragma once

#include <QAbstractItemModel>
#include <QHash>
#include <QString>
#include <QVector>
#include <QWidget>
#include <memory>

#include "core/fileinfo.h"
#include "core/filepath.h"
#include "filelauncher.h"

class QAction;
class QMessageBox;
class QModelIndex;

namespace Fm {
class FileOperation;
class Folder;
class FolderModel;
class ProxyFolderModel;
} // namespace Fm

namespace sakhr::fm {

class FileIconView;
class GridArea;
class NavigationBar;
class Sidebar;
class TitleBar;
class NameFilter;

// The window the concept draws, with the libfm-qt engine underneath: the
// libfm-qt folder model is what lists a folder, watches it, resolves a MIME
// type and loads a thumbnail; libfm-qt's file operations are what copies,
// moves, trashes and deletes. What is ours is every pixel and every shortcut.
class FileManagerWindow : public QWidget
{
    Q_OBJECT
public:
    explicit FileManagerWindow(QWidget *parent = nullptr);
    ~FileManagerWindow() override;

    // Navigation
    void browseTo(const Fm::FilePath &path, bool remember = true);
    void browseToPathText(const QString &text);
    void goBack();
    void goForward();
    void goUp();
    void refresh();

    Fm::FilePath currentPath() const { return current_; }
    QString currentPathString() const;
    QString displayPath() const;

    // Behaviour. The shortcuts, the context menu and the test all come through
    // these, so what the test proves is what a key press does.
    void openSelection();
    void copySelection();
    void cutSelection();
    void paste();
    void deleteSelectionToTrash();
    void deleteSelectionPermanently();
    void renameSelection();
    void newFolder();
    void showProperties();
    void selectAllItems();
    void setSearchText(const QString &text);
    void focusSearch();
    void showContextMenu(const QPoint &globalPos);

    // For the test and for the screenshot frames.
    FileIconView *iconView() const { return view_; }
    Sidebar *sidebar() const { return sidebar_; }
    NavigationBar *navigation() const { return nav_; }
    TitleBar *titleBar() const { return title_; }
    QAction *action(const QString &id) const { return actions_.value(id); }
    int itemCount() const;
    QStringList itemNames() const;
    bool renameInProgress() const;

    // The real confirmation, built but not shown, so the screenshot frame can
    // show the same dialog the Delete shortcut puts up.
    QMessageBox *createDeleteConfirmation(int count) const;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void buildChrome();
    void buildActions();
    void updateChrome();
    QModelIndexList selectedIndexes() const;
    Fm::FilePathList selectedPaths() const;
    Fm::FileInfoList selectedFileInfos() const;
    QString uniqueFolderName() const;
    bool confirmPermanentDelete(int count);
    void applyRename(const QModelIndex &index, const QString &newName);
    void watch(Fm::FileOperation *operation);

    TitleBar *title_ = nullptr;
    NavigationBar *nav_ = nullptr;
    Sidebar *sidebar_ = nullptr;
    GridArea *grid_ = nullptr;
    FileIconView *view_ = nullptr;

    Fm::FolderModel *source_ = nullptr;
    Fm::ProxyFolderModel *proxy_ = nullptr;
    Fm::FileLauncher launcher_;
    std::unique_ptr<NameFilter> filter_;
    bool filterAdded_ = false;

    Fm::FilePathList cutPaths_;
    QVector<Fm::FilePath> history_;
    int historyIndex_ = -1;
    Fm::FilePath current_;

    QHash<QString, QAction *> actions_;
};

} // namespace sakhr::fm
