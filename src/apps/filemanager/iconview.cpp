#include "iconview.h"

#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>
#include <QFontMetrics>
#include <QImage>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QResizeEvent>
#include <QScrollBar>

#include "core/fileinfo.h"
#include "foldermodel.h"
#include "proxyfoldermodel.h"
#include "core/glyphs.h"
#include "fileoperation.h"
#include "core/theme.h"
#include "core/fieldchrome.h"

#include "tokens.h"

namespace sakhr::fm {
namespace {

// The name box: Enter commits, Escape cancels, and losing the focus does
// neither. Focus moves for reasons of its own while a key press is still being
// delivered, and cancelling on that would throw away the rename.
class RenameEdit : public QLineEdit
{
public:
    explicit RenameEdit(FileIconView *view)
        : QLineEdit(view)
        , view_(view)
    {
    }

protected:
    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            view_->cancelRename();
            event->accept();
            return;
        }
        QLineEdit::keyPressEvent(event);
    }

private:
    FileIconView *view_;
};

} // namespace

// ---- SakhrItemDelegate ------------------------------------------------------

SakhrItemDelegate::SakhrItemDelegate(FileIconView *view)
    : QStyledItemDelegate(view)
    , view_(view)
{
}

QSize SakhrItemDelegate::sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const
{
    return QSize(tokens::cellMinWidth + tokens::gridGapH, tokens::cellRowHeight);
}

void SakhrItemDelegate::paint(QPainter *painter, const QStyleOptionViewItem &option,
                              const QModelIndex &index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF cell = QRectF(option.rect).adjusted(2, 2, -2, -2);
    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered = option.state & QStyle::State_MouseOver;

    if (selected || hovered) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(selected ? tokens::cellSelected : tokens::cellHover);
        painter->drawRoundedRect(cell, tokens::radiusSidebarItem, tokens::radiusSidebarItem);
    }

    // The folder a drag would land in.
    if (view_->dropTarget().isValid() && index == view_->dropTarget()) {
        painter->setPen(QPen(tokens::winBorder, 1));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(cell.adjusted(0.5, 0.5, -0.5, -0.5), tokens::radiusSidebarItem,
                                 tokens::radiusSidebarItem);
    }

    const auto info = view_->fileInfo(index);
    const bool isDir = info ? info->isDir() : false;

    const QFont labelFont = theme::arabicFont(tokens::fontCellLabel);
    const QFontMetrics labelMetrics(labelFont);
    const int labelHeight = labelMetrics.height();
    const int block = tokens::cellIcon + tokens::cellGap + labelHeight;
    const qreal top = cell.top() + (cell.height() - block) / 2.0;

    const QRectF iconBox(cell.center().x() - tokens::cellIcon / 2.0, top, tokens::cellIcon,
                         tokens::cellIcon);

    // A thumbnail when the engine has one, otherwise our own stroke icon.
    const QImage thumbnail = view_->sourceModel()
        ? view_->sourceModel()->thumbnailFromIndex(
              view_->proxyModel() ? view_->proxyModel()->mapToSource(index) : index,
              tokens::cellIcon)
        : QImage();
    if (!thumbnail.isNull()) {
        const QImage scaled = thumbnail.scaled(tokens::cellIcon, tokens::cellIcon,
                                               Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const QRectF target(iconBox.center().x() - scaled.width() / 2.0,
                            iconBox.center().y() - scaled.height() / 2.0, scaled.width(),
                            scaled.height());
        painter->drawImage(target, scaled);
    } else {
        paintGlyph(*painter, isDir ? Glyph::Folder : Glyph::FilePage, iconBox,
                   isDir ? tokens::folderIcon : tokens::fileIcon);
    }

    painter->setFont(labelFont);
    painter->setPen(selected ? tokens::cellSelectedText : tokens::cellLabel);
    const QString name = info ? info->displayName() : index.data(Qt::DisplayRole).toString();
    const int textWidth = qMax(10, static_cast<int>(cell.width()) - 8);
    const QString elided = labelMetrics.elidedText(name, Qt::ElideMiddle, textWidth);
    const QRectF textRect(cell.left() + 4, top + tokens::cellIcon + tokens::cellGap,
                          cell.width() - 8, labelHeight);
    painter->drawText(textRect, Qt::AlignHCenter | Qt::AlignTop, elided);

    painter->restore();
}

// ---- FileIconView -----------------------------------------------------------

FileIconView::FileIconView(QWidget *parent)
    : QListView(parent)
{
    setViewMode(QListView::IconMode);
    setResizeMode(QListView::Adjust);
    setMovement(QListView::Static);
    setUniformItemSizes(true);
    setWordWrap(false);
    setTextElideMode(Qt::ElideMiddle);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setFocusPolicy(Qt::StrongFocus);
    setFrameShape(QFrame::NoFrame);
    setMouseTracking(true);
    setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);

    // The grid is painted by this widget, not by the viewport, so the window's
    // rounded corner stays visible under it.
    setViewportMargins(tokens::gridPaddingH, tokens::gridPaddingV, tokens::gridPaddingH,
                       tokens::gridPaddingV);
    viewport()->setAutoFillBackground(false);
    setStyleSheet(QStringLiteral("QListView { background: transparent; border: none; }"
                                 "QScrollBar:vertical { background: transparent; width: 8px;"
                                 "  margin: 0; }"
                                 "QScrollBar::handle:vertical { background: #c2c6cb;"
                                 "  border-radius: 4px; min-height: 24px; }"
                                 "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical"
                                 "  { height: 0; }"
                                 "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical"
                                 "  { background: transparent; }"));

    setItemDelegate(new SakhrItemDelegate(this));
    updateGrid();
}

void FileIconView::setModels(Fm::FolderModel *source, Fm::ProxyFolderModel *proxy)
{
    source_ = source;
    proxy_ = proxy;
    setModel(proxy);
    if (source_) {
        source_->cacheThumbnails(tokens::cellIcon);
        connect(source_, &Fm::FolderModel::thumbnailLoaded, this,
                [this](const QModelIndex &, int) { viewport()->update(); });
    }
}

std::shared_ptr<const Fm::FileInfo> FileIconView::fileInfo(const QModelIndex &index) const
{
    if (!proxy_ || !index.isValid())
        return nullptr;
    return proxy_->fileInfoFromIndex(index);
}

QModelIndex FileIconView::indexOfFile(const QString &name) const
{
    if (!proxy_)
        return QModelIndex();
    for (int row = 0; row < proxy_->rowCount(); ++row) {
        const QModelIndex index = proxy_->index(row, 0);
        const auto info = proxy_->fileInfoFromIndex(index);
        if (info && info->displayName() == name)
            return index;
    }
    return QModelIndex();
}

void FileIconView::selectFile(const QString &name)
{
    const QModelIndex index = indexOfFile(name);
    if (!index.isValid())
        return;
    // The current index first, then the selection: setting the current index
    // after a selection clears it.
    setCurrentIndex(index);
    selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
    scrollTo(index);
}

void FileIconView::updateGrid()
{
    // The scrollbar, when it appears, is 8px of the same width, and it is what
    // makes the third column fall off the edge on a 780px window. Counting it
    // in first is what keeps the concept's three columns three columns.
    const int usable = width() - 2 * tokens::gridPaddingH - 8;
    // n cells have n-1 gaps between them, so the trailing gap is added before
    // dividing: 569px of usable width is three 190px cells, not two.
    int columns = (usable + tokens::gridGapH) / (tokens::cellMinWidth + tokens::gridGapH);
    columns = qBound(1, columns, 8);
    const int cellWidth = qMax(tokens::cellMinWidth, usable / columns);
    setGridSize(QSize(cellWidth, tokens::cellRowHeight));
}

void FileIconView::resizeEvent(QResizeEvent *event)
{
    QListView::resizeEvent(event);
    updateGrid();
}

// QListView claims F2 for its own (disabled) editor before the window's
// shortcut sees it, so the grid handles the key itself. Only one of the two
// runs: if the shortcut fires, this never sees the key.
void FileIconView::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_F2 && event->modifiers() == Qt::NoModifier
        && currentIndex().isValid()) {
        beginRename(currentIndex());
        event->accept();
        return;
    }
    QListView::keyPressEvent(event);
}

bool FileIconView::dropUrlsOn(const QModelIndex &target, const QList<QUrl> &urls,
                              Qt::DropAction action)
{
    if (!proxy_ || !target.isValid())
        return false;
    const auto info = proxy_->fileInfoFromIndex(target);
    if (!info || !info->isDir())
        return false;

    Fm::FilePathList paths;
    for (const QUrl &url : urls) {
        if (!url.isLocalFile())
            continue;
        const QByteArray local = url.toLocalFile().toUtf8();
        paths.push_back(Fm::FilePath::fromLocalPath(local.constData()));
    }
    if (paths.empty())
        return false;

    const Fm::FilePath destination = info->path();
    Fm::FileOperation *operation = (action == Qt::MoveAction)
        ? Fm::FileOperation::moveFiles(paths, destination, this)
        : Fm::FileOperation::copyFiles(paths, destination, this);
    return operation != nullptr;
}

void FileIconView::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData() && event->mimeData()->hasUrls())
        event->acceptProposedAction();
    else
        QListView::dragEnterEvent(event);
}

void FileIconView::dragMoveEvent(QDragMoveEvent *event)
{
    const QModelIndex target = indexAt(event->position().toPoint());
    QPersistentModelIndex next;
    if (target.isValid()) {
        const auto info = fileInfo(target);
        if (info && info->isDir())
            next = QPersistentModelIndex(target);
    }
    if (next != dropTarget_) {
        dropTarget_ = next;
        viewport()->update();
    }
    if (next.isValid())
        event->acceptProposedAction();
    else
        QListView::dragMoveEvent(event);
}

void FileIconView::dragLeaveEvent(QDragLeaveEvent *event)
{
    if (dropTarget_.isValid()) {
        dropTarget_ = QPersistentModelIndex();
        viewport()->update();
    }
    QListView::dragLeaveEvent(event);
}

void FileIconView::dropEvent(QDropEvent *event)
{
    const QModelIndex target = indexAt(event->position().toPoint());
    const QList<QUrl> urls = event->mimeData() ? event->mimeData()->urls() : QList<QUrl>();
    const bool handled = dropUrlsOn(target, urls, event->proposedAction());
    dropTarget_ = QPersistentModelIndex();
    viewport()->update();
    if (handled) {
        event->acceptProposedAction();
        return;
    }
    QListView::dropEvent(event);
}

void FileIconView::contextMenuEvent(QContextMenuEvent *event)
{
    const QModelIndex index = indexAt(event->pos());
    if (index.isValid() && !selectionModel()->isSelected(index))
        selectionModel()->select(index, QItemSelectionModel::ClearAndSelect);
    Q_EMIT contextMenuRequested(event->globalPos());
    event->accept();
}

void FileIconView::beginRename(const QModelIndex &index)
{
    if (!index.isValid())
        return;
    cancelRename();

    renaming_ = index;
    editor_ = new RenameEdit(this);
    editor_->setObjectName(QStringLiteral("renameEditor"));
    editor_->setFont(theme::arabicFont(tokens::fontCellLabel));
    editor_->setAlignment(Qt::AlignHCenter);
    // The same field chrome as the path bar: a rename box and a path field are the
    // same field, and the border here had already drifted a step darker.
    editor_->setStyleSheet(sakhr::pane::inputChrome() + QStringLiteral(
        "QLineEdit { padding: 0 4px;"
        "  selection-background-color: #cfd3d8; selection-color: #23262a; }"));
    const auto info = fileInfo(index);
    editor_->setText(info ? info->displayName() : index.data(Qt::DisplayRole).toString());
    editor_->selectAll();

    connect(editor_, &QLineEdit::returnPressed, this, &FileIconView::commitRename);

    placeEditor(index);
    editor_->show();
    editor_->setFocus(Qt::OtherFocusReason);
}

void FileIconView::placeEditor(const QModelIndex &index)
{
    if (!editor_)
        return;
    const QRect cell = visualRect(index);
    const int labelHeight = QFontMetrics(theme::arabicFont(tokens::fontCellLabel)).height() + 6;
    QRect box(cell.left() + 4, cell.bottom() - tokens::gridPaddingV - labelHeight,
              cell.width() - 8, labelHeight);
    if (box.width() < 40)
        box.setWidth(40);
    editor_->setGeometry(box);
}

void FileIconView::commitRename()
{
    if (!editor_)
        return;
    const QString name = editor_->text().trimmed();
    const QModelIndex index = renaming_;
    editor_->disconnect(this);
    editor_->deleteLater();
    editor_ = nullptr;
    renaming_ = QModelIndex();
    if (name.isEmpty())
        return;
    Q_EMIT renameRequested(index, name);
}

void FileIconView::cancelRename()
{
    if (!editor_)
        return;
    editor_->disconnect(this);
    editor_->deleteLater();
    editor_ = nullptr;
    renaming_ = QModelIndex();
    setFocus(Qt::OtherFocusReason);
}

} // namespace sakhr::fm
