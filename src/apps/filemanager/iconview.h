#pragma once

#include <QListView>
#include <QPersistentModelIndex>
#include <QStyledItemDelegate>
#include <memory>

class QLineEdit;

namespace Fm {
class FolderModel;
class ProxyFolderModel;
class FileInfo;
} // namespace Fm

namespace sakhr::fm {

// The grid. A QListView so selection, keyboard navigation, the rubber band and
// the scroll area are Qt's, over the libfm-qt model so the items, the MIME
// types, the change watching and the thumbnails are the engine's. Everything
// drawn is ours: the 42px stroke folder and page, the 12px label, the hover and
// selection fills, and the grid the concept lays out.
class FileIconView : public QListView
{
    Q_OBJECT
public:
    explicit FileIconView(QWidget *parent = nullptr);

    void setModels(Fm::FolderModel *source, Fm::ProxyFolderModel *proxy);
    Fm::FolderModel *sourceModel() const { return source_; }
    Fm::ProxyFolderModel *proxyModel() const { return proxy_; }

    std::shared_ptr<const Fm::FileInfo> fileInfo(const QModelIndex &index) const;
    QModelIndex indexOfFile(const QString &name) const;
    void selectFile(const QString &name);

    // Windows renames in place, so this is an editor laid over the cell, not a
    // dialog.
    void beginRename(const QModelIndex &index);
    void commitRename();
    void cancelRename();
    bool isRenaming() const { return editor_ != nullptr; }
    QLineEdit *renameEditor() const { return editor_; }

    // The grid the concept draws: equal columns, a cell 42 + 6 + label high,
    // laid out on the concept's row pitch.
    void updateGrid();

    // A drop onto a folder icon goes into that folder, not into the one on
    // screen. The engine does the copy or the move; this only picks the target.
    QModelIndex dropTarget() const { return dropTarget_; }
    bool dropUrlsOn(const QModelIndex &target, const QList<QUrl> &urls, Qt::DropAction action);

Q_SIGNALS:
    void renameRequested(const QModelIndex &index, const QString &newName);
    void contextMenuRequested(const QPoint &globalPos);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

private:
    void placeEditor(const QModelIndex &index);

    Fm::FolderModel *source_ = nullptr;
    Fm::ProxyFolderModel *proxy_ = nullptr;
    QLineEdit *editor_ = nullptr;
    QModelIndex renaming_;
    QPersistentModelIndex dropTarget_;
};

// Paints one cell: the icon, the label under it, and nothing else.
class SakhrItemDelegate : public QStyledItemDelegate
{
    Q_OBJECT
public:
    explicit SakhrItemDelegate(FileIconView *view);

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override;

private:
    FileIconView *view_;
};

} // namespace sakhr::fm
