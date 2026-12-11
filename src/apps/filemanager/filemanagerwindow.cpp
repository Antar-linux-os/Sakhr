#include "filemanagerwindow.h"

#include <glib.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QStandardPaths>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "chrome.h"
#include "fileoperation.h"
#include "core/folder.h"
#include "foldermodel.h"
#include "proxyfoldermodel.h"
#include "core/theme.h"
#include "filepropsdialog.h"
#include "iconview.h"
#include "tokens.h"

namespace sakhr::fm {

// The in-folder search. libfm-qt's proxy model already knows how to hide rows,
// so the search box is a filter over the engine's own list rather than a second
// listing of the folder.
class NameFilter : public Fm::ProxyFolderModelFilter
{
public:
    QString pattern;

    bool filterAcceptsRow(const Fm::ProxyFolderModel *,
                          const std::shared_ptr<const Fm::FileInfo> &info) const override
    {
        if (pattern.isEmpty())
            return true;
        if (!info)
            return true;
        return info->displayName().contains(pattern, Qt::CaseInsensitive);
    }
};

namespace {

Fm::FilePath pathFromString(const QString &text)
{
    const QByteArray local = text.toUtf8();
    return Fm::FilePath::fromPathStr(local.constData());
}

QString stringFromPath(const Fm::FilePath &path)
{
    if (!path.isValid())
        return QString();
    return QString::fromUtf8(path.toString().get());
}

// The dialogs that pop over the window wear the window's own palette.
void styleLight(QWidget *widget)
{
    widget->setPalette(lightPalette());
    widget->setFont(theme::arabicFont(tokens::fontPathField));
    widget->setLayoutDirection(Qt::RightToLeft);
}

} // namespace

FileManagerWindow::FileManagerWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("الملفات — صخر"));
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    resize(tokens::defaultWindowWidth, tokens::defaultWindowHeight);

    buildChrome();
    buildActions();

    source_ = new Fm::FolderModel();
    source_->setParent(this);
    proxy_ = new Fm::ProxyFolderModel(this);
    proxy_->setSourceModel(source_);
    proxy_->setShowHidden(false);
    proxy_->setFolderFirst(true);
    proxy_->sort(Fm::FolderModel::ColumnFileName, Qt::AscendingOrder);
    view_->setModels(source_, proxy_);

    connect(view_, &QListView::activated, this, [this](const QModelIndex &) { openSelection(); });
    connect(view_, &FileIconView::renameRequested, this, &FileManagerWindow::applyRename);

    browseTo(Fm::FilePath::homeDir());
}

FileManagerWindow::~FileManagerWindow()
{
    if (filter_ && filterAdded_ && proxy_)
        proxy_->removeFilter(filter_.get());
}

void FileManagerWindow::buildChrome()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(tokens::windowBorder, tokens::windowBorder, tokens::windowBorder,
                              tokens::windowBorder);
    outer->setSpacing(0);

    title_ = new TitleBar(QStringLiteral("الملفات — صخر"), this);
    nav_ = new NavigationBar(this);
    sidebar_ = new Sidebar(this);
    view_ = new FileIconView(this);

    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    // RTL: the first widget lands on the right, so the sidebar is on the right
    // and the grid takes the rest, as the concept has them.
    grid_ = new GridArea(this);
    auto *gridLayout = new QVBoxLayout(grid_);
    gridLayout->setContentsMargins(0, 0, 0, 0);
    gridLayout->setSpacing(0);
    gridLayout->addWidget(view_);

    body->addWidget(sidebar_);
    body->addWidget(grid_, 1);

    outer->addWidget(title_);
    outer->addWidget(nav_);
    outer->addLayout(body, 1);

    connect(title_, &TitleBar::closeClicked, this, &QWidget::close);
    connect(title_, &TitleBar::minimizeClicked, this, &QWidget::showMinimized);
    connect(title_, &TitleBar::maximizeClicked, this, [this]() {
        if (isMaximized())
            showNormal();
        else
            showMaximized();
    });

    connect(nav_, &NavigationBar::backClicked, this, &FileManagerWindow::goBack);
    connect(nav_, &NavigationBar::forwardClicked, this, &FileManagerWindow::goForward);
    connect(nav_, &NavigationBar::pathEntered, this, &FileManagerWindow::browseToPathText);
    connect(nav_, &NavigationBar::searchChanged, this, &FileManagerWindow::setSearchText);
    connect(nav_, &NavigationBar::menuClicked, this, [this]() {
        const QPoint corner = nav_->mapToGlobal(QPoint(nav_->width() / 2, nav_->height()));
        showContextMenu(corner);
    });

    connect(sidebar_, &Sidebar::placeActivated, this,
            [this](const QString &path) { browseTo(pathFromString(path)); });
}

void FileManagerWindow::buildActions()
{
    // File actions belong to the grid: with the cursor in the search box,
    // Ctrl+C has to copy text, not files. The window actions are the ones no
    // text field wants.
    auto addToView = [this](const QString &id, const QKeySequence &key,
                            void (FileManagerWindow::*slot)()) {
        auto *action = new QAction(this);
        action->setObjectName(id);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WidgetShortcut);
        connect(action, &QAction::triggered, this, slot);
        view_->addAction(action);
        actions_.insert(id, action);
    };
    auto addToWindow = [this](const QString &id, const QKeySequence &key,
                              void (FileManagerWindow::*slot)()) {
        auto *action = new QAction(this);
        action->setObjectName(id);
        action->setShortcut(key);
        action->setShortcutContext(Qt::WindowShortcut);
        connect(action, &QAction::triggered, this, slot);
        addAction(action);
        actions_.insert(id, action);
    };

    // The Windows keys, in the plan's order (section 5).
    addToView(QStringLiteral("copy"), QKeySequence(QStringLiteral("Ctrl+C")),
              &FileManagerWindow::copySelection);
    addToView(QStringLiteral("cut"), QKeySequence(QStringLiteral("Ctrl+X")),
              &FileManagerWindow::cutSelection);
    addToView(QStringLiteral("paste"), QKeySequence(QStringLiteral("Ctrl+V")),
              &FileManagerWindow::paste);
    addToView(QStringLiteral("trash"), QKeySequence(Qt::Key_Delete),
              &FileManagerWindow::deleteSelectionToTrash);
    addToView(QStringLiteral("delete"), QKeySequence(Qt::SHIFT | Qt::Key_Delete),
              &FileManagerWindow::deleteSelectionPermanently);
    // F2 is the grid's own key: QListView claims it before a shortcut does, so
    // FileIconView::keyPressEvent starts the rename. The action exists for the
    // menu and carries the key for display only.
    {
        auto *rename = new QAction(this);
        rename->setObjectName(QStringLiteral("rename"));
        rename->setShortcut(QKeySequence(Qt::Key_F2));
        connect(rename, &QAction::triggered, this, &FileManagerWindow::renameSelection);
        actions_.insert(QStringLiteral("rename"), rename);
    }
    addToView(QStringLiteral("selectAll"), QKeySequence(QStringLiteral("Ctrl+A")),
              &FileManagerWindow::selectAllItems);
    addToView(QStringLiteral("upKey"), QKeySequence(Qt::Key_Backspace),
              &FileManagerWindow::goUp);
    // Enter and double-click are the view's own (QListView emits activated);
    // this one exists so the context menu can offer the same thing.
    addToView(QStringLiteral("open"), QKeySequence(), &FileManagerWindow::openSelection);

    addToWindow(QStringLiteral("back"), QKeySequence(Qt::ALT | Qt::Key_Left),
                &FileManagerWindow::goBack);
    addToWindow(QStringLiteral("forward"), QKeySequence(Qt::ALT | Qt::Key_Right),
                &FileManagerWindow::goForward);
    addToWindow(QStringLiteral("up"), QKeySequence(Qt::ALT | Qt::Key_Up),
                &FileManagerWindow::goUp);
    addToWindow(QStringLiteral("refresh"), QKeySequence(Qt::Key_F5),
                &FileManagerWindow::refresh);
    addToWindow(QStringLiteral("find"), QKeySequence(QStringLiteral("Ctrl+F")),
                &FileManagerWindow::focusSearch);
    addToWindow(QStringLiteral("newFolder"), QKeySequence(QStringLiteral("Ctrl+Shift+N")),
                &FileManagerWindow::newFolder);
    addToWindow(QStringLiteral("properties"), QKeySequence(Qt::ALT | Qt::Key_Return),
                &FileManagerWindow::showProperties);
}

// ---- navigation -------------------------------------------------------------

void FileManagerWindow::browseTo(const Fm::FilePath &path, bool remember)
{
    if (!path.isValid())
        return;
    // No isValid() gate here: a folder is valid only once the engine has
    // listed it, and the listing is what we are asking for.
    const auto folder = Fm::Folder::fromPath(path);
    if (!folder)
        return;

    source_->setFolder(folder);
    current_ = path;

    if (remember) {
        if (historyIndex_ + 1 < history_.size())
            history_.resize(historyIndex_ + 1);
        if (history_.isEmpty() || !(history_.last() == path))
            history_.append(path);
        historyIndex_ = history_.size() - 1;
    }

    // The search belongs to the folder it was typed in.
    if (!nav_->searchText().isEmpty())
        nav_->setSearchText(QString());
    setSearchText(QString());

    updateChrome();
    view_->setFocus(Qt::OtherFocusReason);
}

void FileManagerWindow::browseToPathText(const QString &text)
{
    QString target = text.trimmed();
    if (target.isEmpty())
        return;
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (target == QStringLiteral("~") || target == QStringLiteral("الرئيسية"))
        target = home;
    else if (target.startsWith(QStringLiteral("~/")) || target.startsWith(QStringLiteral("~\\")))
        target = home + target.mid(1);
    else if (target.startsWith(QStringLiteral("الرئيسية/")))
        target = home + target.mid(QStringLiteral("الرئيسية").size());
    else if (!target.startsWith(QLatin1Char('/')))
        target = currentPathString() + QLatin1Char('/') + target;

    browseTo(pathFromString(target));
}

void FileManagerWindow::goBack()
{
    if (historyIndex_ <= 0)
        return;
    --historyIndex_;
    browseTo(history_.at(historyIndex_), false);
}

void FileManagerWindow::goForward()
{
    if (historyIndex_ + 1 >= history_.size())
        return;
    ++historyIndex_;
    browseTo(history_.at(historyIndex_), false);
}

void FileManagerWindow::goUp()
{
    if (!current_.isValid() || !current_.hasParent())
        return;
    browseTo(current_.parent());
}

void FileManagerWindow::refresh()
{
    if (source_) {
        const auto folder = source_->folder();
        if (folder)
            folder->reload();
    }
    view_->viewport()->update();
}

QString FileManagerWindow::currentPathString() const
{
    return stringFromPath(current_);
}

QString FileManagerWindow::displayPath() const
{
    const QString path = currentPathString();
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (path == home)
        return QStringLiteral("الرئيسية");
    if (path.startsWith(home + QLatin1Char('/')))
        return QStringLiteral("الرئيسية") + path.mid(home.size());
    return path;
}

void FileManagerWindow::updateChrome()
{
    nav_->setPathText(displayPath());
    nav_->setHistoryEnabled(historyIndex_ > 0, historyIndex_ + 1 < history_.size());
    sidebar_->setCurrentPath(currentPathString());
}

// ---- selection --------------------------------------------------------------

QModelIndexList FileManagerWindow::selectedIndexes() const
{
    if (!view_ || !view_->selectionModel())
        return QModelIndexList();
    QModelIndexList list;
    for (const QModelIndex &index : view_->selectionModel()->selectedIndexes()) {
        // The engine's model has the list columns behind column 0, and a
        // selection can report one index per column; the grid shows column 0.
        if (index.isValid() && index.column() == 0)
            list.append(index);
    }
    return list;
}

Fm::FileInfoList FileManagerWindow::selectedFileInfos() const
{
    Fm::FileInfoList files;
    for (const QModelIndex &index : selectedIndexes()) {
        const auto info = proxy_->fileInfoFromIndex(index);
        if (info)
            files.push_back(info);
    }
    return files;
}

Fm::FilePathList FileManagerWindow::selectedPaths() const
{
    Fm::FilePathList paths;
    for (const auto &info : selectedFileInfos())
        paths.push_back(info->path());
    return paths;
}

void FileManagerWindow::selectAllItems()
{
    if (view_->model())
        view_->selectAll();
}

int FileManagerWindow::itemCount() const
{
    return proxy_ ? proxy_->rowCount() : 0;
}

QStringList FileManagerWindow::itemNames() const
{
    QStringList names;
    if (!proxy_)
        return names;
    for (int row = 0; row < proxy_->rowCount(); ++row) {
        const auto info = proxy_->fileInfoFromIndex(proxy_->index(row, 0));
        if (info)
            names.append(info->displayName());
    }
    return names;
}

bool FileManagerWindow::renameInProgress() const
{
    return view_->isRenaming();
}

// ---- the behaviours ---------------------------------------------------------

void FileManagerWindow::openSelection()
{
    const Fm::FileInfoList files = selectedFileInfos();
    if (files.empty())
        return;
    if (files.size() == 1 && files.front()->isDir()) {
        browseTo(files.front()->path());
        return;
    }
    // Everything else goes to whatever the desktop says owns the type: the
    // engine asks GIO for the default application.
    launcher_.launchFiles(this, files);
}

void FileManagerWindow::copySelection()
{
    const QModelIndexList indexes = selectedIndexes();
    if (indexes.isEmpty())
        return;
    QMimeData *mime = proxy_->mimeData(indexes);
    if (!mime)
        return;
    cutPaths_.clear();
    QGuiApplication::clipboard()->setMimeData(mime);
}

void FileManagerWindow::cutSelection()
{
    const QModelIndexList indexes = selectedIndexes();
    if (indexes.isEmpty())
        return;
    QMimeData *mime = proxy_->mimeData(indexes);
    if (!mime)
        return;
    // A cut is a copy plus the window's own note that the paste should move.
    // The note is kept here rather than in the clipboard: the clipboard carries
    // the same URI list every file manager understands, and a paste from
    // another application is a copy, which is the right default.
    cutPaths_ = selectedPaths();
    QGuiApplication::clipboard()->setMimeData(mime);
}

void FileManagerWindow::paste()
{
    const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
    if (!mime || !mime->hasUrls() || !current_.isValid())
        return;

    Fm::FilePathList paths;
    const QList<QUrl> urls = mime->urls();
    for (const QUrl &url : urls) {
        if (!url.isLocalFile())
            continue;
        const QByteArray local = url.toLocalFile().toUtf8();
        paths.push_back(Fm::FilePath::fromLocalPath(local.constData()));
    }
    if (paths.empty())
        return;

    const bool cut = !cutPaths_.empty();
    Fm::FileOperation *operation = cut ? Fm::FileOperation::moveFiles(paths, current_, this)
                                       : Fm::FileOperation::copyFiles(paths, current_, this);
    if (!operation)
        return;
    if (cut) {
        // A cut is spent once it has been pasted, as on Windows.
        cutPaths_.clear();
        QGuiApplication::clipboard()->clear();
    }
    watch(operation);
}

void FileManagerWindow::deleteSelectionToTrash()
{
    const Fm::FilePathList paths = selectedPaths();
    if (paths.empty())
        return;
    // The engine's trash job, which is GIO's: the file lands in the user's
    // trash with its original path recorded, and can be put back.
    Fm::FileOperation *operation = Fm::FileOperation::trashFiles(paths, false, this);
    if (operation)
        watch(operation);
}

void FileManagerWindow::deleteSelectionPermanently()
{
    const Fm::FilePathList paths = selectedPaths();
    if (paths.empty())
        return;
    if (!confirmPermanentDelete(static_cast<int>(paths.size())))
        return;
    Fm::FileOperation *operation = Fm::FileOperation::deleteFiles(paths, false, this);
    if (operation)
        watch(operation);
}

QMessageBox *FileManagerWindow::createDeleteConfirmation(int count) const
{
    auto *box = new QMessageBox(const_cast<FileManagerWindow *>(this));
    box->setIcon(QMessageBox::Warning);
    box->setWindowTitle(QStringLiteral("حذف نهائي"));
    box->setText(count == 1 ? QStringLiteral("هتحذف العنصر ده نهائي؟")
                            : QStringLiteral("هتحذف %1 عنصر نهائي؟").arg(count));
    box->setInformativeText(QStringLiteral("مش هيروح لسلة المحذوفات، ومش هينفع ترجع فيه."));
    box->addButton(QStringLiteral("حذف"), QMessageBox::DestructiveRole);
    box->addButton(QStringLiteral("إلغاء"), QMessageBox::RejectRole);
    styleLight(box);
    return box;
}

bool FileManagerWindow::confirmPermanentDelete(int count)
{
    QMessageBox *box = createDeleteConfirmation(count);
    box->setAttribute(Qt::WA_DeleteOnClose, false);
    box->exec();
    QAbstractButton *confirm = box->buttons().isEmpty() ? nullptr : box->buttons().first();
    const bool accepted = box->clickedButton() == confirm;
    delete box;
    return accepted;
}

void FileManagerWindow::renameSelection()
{
    const QModelIndexList indexes = selectedIndexes();
    if (indexes.size() != 1)
        return;
    view_->beginRename(indexes.first());
}

void FileManagerWindow::applyRename(const QModelIndex &index, const QString &newName)
{
    const auto info = proxy_->fileInfoFromIndex(index);
    if (!info)
        return;
    const QString trimmed = newName.trimmed();
    if (trimmed.isEmpty() || trimmed.contains(QLatin1Char('/')) || trimmed == info->displayName())
        return;
    const QByteArray name = trimmed.toUtf8();
    const Fm::FilePath destination = current_.child(name.constData());
    if (QFileInfo::exists(QString::fromUtf8(destination.toString().get()))) {
        // Never replace by renaming: say so and leave both files alone.
        QMessageBox box(QMessageBox::Warning, QStringLiteral("إعادة تسمية"),
                        QStringLiteral("فيه حاجة بنفس الاسم ده في المجلد."), QMessageBox::Ok,
                        this);
        styleLight(&box);
        box.exec();
        return;
    }
    // A rename inside one folder is a single GIO move. The engine's file
    // operation is used where it earns its keep, on copy, move, trash and
    // delete, where it brings progress and conflict handling; here it would
    // only add a progress dialog for a call that returns at once.
    GError *error = nullptr;
    if (!g_file_move(info->path().gfile().get(), destination.gfile().get(),
                     GFileCopyFlags(G_FILE_COPY_NOFOLLOW_SYMLINKS), nullptr, nullptr, nullptr,
                     &error)) {
        QMessageBox box(QMessageBox::Warning, QStringLiteral("إعادة تسمية"),
                        QStringLiteral("مش هينفع نغيّر الاسم."), QMessageBox::Ok, this);
        if (error) {
            box.setInformativeText(QString::fromUtf8(error->message));
            g_error_free(error);
        }
        styleLight(&box);
        box.exec();
        return;
    }
    refresh();
}

QString FileManagerWindow::uniqueFolderName() const
{
    const QString base = QStringLiteral("مجلد جديد");
    const QString directory = currentPathString();
    QString name = base;
    int counter = 2;
    auto taken = [&](const QString &candidate) {
        return QFileInfo::exists(directory + QLatin1Char('/') + candidate);
    };
    while (taken(name))
        name = base + QLatin1Char(' ') + QString::number(counter++);
    return name;
}

void FileManagerWindow::newFolder()
{
    const auto folder = source_ ? source_->folder() : nullptr;
    if (!folder || !folder->isValid())
        return;
    const QString name = uniqueFolderName();
    const QByteArray utf8 = name.toUtf8();
    GError *error = nullptr;
    // libfm-qt 2.1.0's Folder::makeDirectory answers false without setting an
    // error, so the window makes the folder on the folder's own GFile: the same
    // GIO call, one layer down, and it reports why when it fails.
    Q_UNUSED(folder);
    if (!g_file_make_directory(current_.child(utf8.constData()).gfile().get(), nullptr, &error)) {
        qWarning("sakhr-filemanager: could not make %s in %s: %s", utf8.constData(),
                 qUtf8Printable(currentPathString()), error ? error->message : "no error reported");
        QMessageBox box(QMessageBox::Warning, QStringLiteral("مجلد جديد"),
                        QStringLiteral("مش هينفع نعمل المجلد هنا."), QMessageBox::Ok, this);
        if (error) {
            box.setInformativeText(QString::fromUtf8(error->message));
            g_error_free(error);
        }
        styleLight(&box);
        box.exec();
        return;
    }
    refresh();
    // Windows drops you straight into typing the name of the folder it just
    // made, so do that once the engine has listed it.
    QTimer::singleShot(150, this, [this, name]() {
        const QModelIndex index = view_->indexOfFile(name);
        if (index.isValid()) {
            view_->selectFile(name);
            view_->beginRename(index);
        }
    });
}

void FileManagerWindow::showProperties()
{
    Fm::FileInfoList files = selectedFileInfos();
    if (files.empty()) {
        const auto folder = source_ ? source_->folder() : nullptr;
        if (folder && folder->info())
            files.push_back(folder->info());
    }
    if (files.empty())
        return;
    Fm::FilePropsDialog::showForFiles(files, this);
}

void FileManagerWindow::setSearchText(const QString &text)
{
    if (!proxy_)
        return;
    if (!filter_)
        filter_ = std::make_unique<NameFilter>();
    filter_->pattern = text.trimmed();
    if (filter_->pattern.isEmpty()) {
        if (filterAdded_) {
            proxy_->removeFilter(filter_.get());
            filterAdded_ = false;
            proxy_->updateFilters();
        }
    } else {
        if (!filterAdded_) {
            proxy_->addFilter(filter_.get());
            filterAdded_ = true;
        }
        proxy_->updateFilters();
    }
    if (nav_->searchText() != text)
        nav_->setSearchText(text);
}

void FileManagerWindow::focusSearch()
{
    nav_->focusSearch();
}

void FileManagerWindow::showContextMenu(const QPoint &globalPos)
{
    QMenu menu(this);
    menu.setLayoutDirection(Qt::RightToLeft);
    menu.setFont(theme::arabicFont(12));
    menu.setStyleSheet(QStringLiteral(
        "QMenu { background: #f7f8f9; border: 1px solid #c2c6cb; border-radius: 5px;"
        "  padding: 4px; color: #33363a; }"
        "QMenu::item { padding: 6px 18px 6px 28px; border-radius: 5px; }"
        "QMenu::item:selected { background: #cfd3d8; color: #23262a; }"
        "QMenu::item:disabled { color: #a8adb3; }"
        "QMenu::separator { height: 1px; background: #d5d8dc; margin: 4px 8px; }"));

    const bool hasSelection = !selectedIndexes().isEmpty();
    auto add = [&](const QString &text, const QString &actionId, bool enabled = true) {
        QAction *entry = menu.addAction(text);
        entry->setEnabled(enabled);
        QAction *source = actions_.value(actionId);
        if (source)
            entry->setShortcut(source->shortcut());
        entry->setShortcutVisibleInContextMenu(true);
        if (source && enabled)
            connect(entry, &QAction::triggered, source, &QAction::trigger);
        return entry;
    };

    add(QStringLiteral("فتح"), QStringLiteral("open"), hasSelection);
    menu.addSeparator();
    add(QStringLiteral("قص"), QStringLiteral("cut"), hasSelection);
    add(QStringLiteral("نسخ"), QStringLiteral("copy"), hasSelection);
    add(QStringLiteral("لصق"), QStringLiteral("paste"));
    menu.addSeparator();
    add(QStringLiteral("مجلد جديد"), QStringLiteral("newFolder"));
    add(QStringLiteral("إعادة تسمية"), QStringLiteral("rename"), hasSelection);
    add(QStringLiteral("حذف"), QStringLiteral("trash"), hasSelection);
    add(QStringLiteral("حذف نهائي"), QStringLiteral("delete"), hasSelection);
    menu.addSeparator();
    add(QStringLiteral("خصائص"), QStringLiteral("properties"));

    menu.exec(globalPos);
}

void FileManagerWindow::watch(Fm::FileOperation *operation)
{
    connect(operation, &Fm::FileOperation::finished, this, [this]() { refresh(); });
}

void FileManagerWindow::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QPainterPath frame;
    frame.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), tokens::radiusWindow,
                         tokens::radiusWindow);
    painter.fillPath(frame, tokens::winBg);
    painter.setPen(QPen(tokens::winBorder, 1));
    painter.drawPath(frame);
}

} // namespace sakhr::fm
