#include "filemanagerwindow.h"

#include <glib.h>

#include <fstream>
#include <string>

#include <QAction>
#include <QApplication>
#include <QProcess>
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
#include <QSet>
#include <QStandardPaths>
#include <QTabBar>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

#include "chrome.h"
#include "fileoperation.h"
#include "core/arabiccount.h"
#include "core/folder.h"
#include "foldermodel.h"
#include "proxyfoldermodel.h"
#include "core/theme.h"
#include "core/volumemanager.h"
#include "filemenu.h"
#include "mountoperation.h"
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

// The kernel writes a space in a mount path as \040 and the like.
QByteArray unescapeMountPath(const QByteArray &raw)
{
    QByteArray out;
    out.reserve(raw.size());
    for (int i = 0; i < raw.size(); ++i) {
        if (raw.at(i) == '\\' && i + 3 < raw.size()) {
            bool ok = false;
            const int value = raw.mid(i + 1, 3).toInt(&ok, 8);
            if (ok) {
                out.append(static_cast<char>(value));
                i += 3;
                continue;
            }
        }
        out.append(raw.at(i));
    }
    return out;
}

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

// The dialogs that pop over the window wear the window's own palette, and their
// buttons wear the toolbar's surface: a default Qt button is a different grey
// and a different corner from anything in the design.
void styleLight(QWidget *widget)
{
    widget->setPalette(lightPalette());
    widget->setFont(theme::arabicFont(tokens::fontPathField));
    widget->setLayoutDirection(Qt::RightToLeft);
    widget->setStyleSheet(QStringLiteral(
        "QMessageBox { background: #eceef0; }"
        "QMessageBox QLabel { color: #2b2d30; }"
        "QPushButton { background: #e3e5e8; border: 1px solid #c2c6cb;"
        "  border-radius: 5px; padding: 5px 16px; color: #33363a; min-width: 72px; }"
        "QPushButton:hover { background: #d9dbde; }"
        "QPushButton:pressed { background: #cfd3d8; }"
        "QPushButton:default { border: 1px solid #9ea3a9; }"));
}

// The stock warning triangle is yellow, and yellow is not in the design. This is
// the same stroke triangle as every other mark, in the toolbar's grey.
void setWarningGlyph(QMessageBox *box)
{
    box->setIcon(QMessageBox::NoIcon);
    box->setIconPixmap(makeGlyphIcon(Glyph::Warning, 34, tokens::toolbarIcon).pixmap(34, 34));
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

    tabs_.append(TabState{});
    currentTab_ = 0;
    // The devices in the sidebar are the engine's volume monitor, not a list we
    // keep: a stick that is plugged in appears, one that is pulled out goes.
    // One volume manager for the window: asking the engine for its global
    // instance twice while the first is still starting up is not something it
    // survives.
    volumes_ = Fm::VolumeManager::globalInstance();
    if (volumes_) {
        connect(volumes_.get(), &Fm::VolumeManager::mountAdded, this,
                [this](const Fm::Mount &) { updateDevices(); });
        connect(volumes_.get(), &Fm::VolumeManager::mountRemoved, this,
                [this](const Fm::Mount &) { updateDevices(); });
    }
    updateDevices();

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

    tabBar_ = new TabBar(this);
    tabBar_->hide();
    connect(tabBar_, &QTabBar::currentChanged, this, [this](int index) {
        if (index >= 0 && index != currentTab_)
            switchTab(index);
    });
    connect(tabBar_, &QTabBar::tabCloseRequested, this, [this](int index) {
        switchTab(index);
        closeCurrentTab();
    });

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
    outer->addWidget(tabBar_);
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
            [this](const QString &path) {
                if (path == QLatin1String("trash:")) {
                    // The same window the desktop tile opens, so there is one
                    // trash in the system and not a second, weaker one here.
                    if (!QProcess::startDetached(QStringLiteral("sakhr-trash"), {}))
                        qWarning("sakhr-filemanager: could not start sakhr-trash");
                    return;
                }
                browseTo(pathFromString(path));
            });
    connect(sidebar_, &Sidebar::deviceActivated, this, &FileManagerWindow::mountDevice);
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
    addToWindow(QStringLiteral("newTab"), QKeySequence(QStringLiteral("Ctrl+T")),
                &FileManagerWindow::openTabHere);
    addToWindow(QStringLiteral("closeTab"), QKeySequence(QStringLiteral("Ctrl+W")),
                &FileManagerWindow::closeCurrentTab);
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

    syncCurrentTab();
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

void FileManagerWindow::updateDevices()
{
    QVector<DeviceEntry> devices;
    QVector<Fm::Volume> deviceVolumes;
    QSet<QString> seen;
    // The local disk first, as the concept draws it: the root of the filesystem
    // is always there.
    devices.append({QStringLiteral("القرص المحلي"), QStringLiteral("/"), true});
    deviceVolumes.append(Fm::Volume{nullptr, false});
    seen.insert(QStringLiteral("/"));

    auto addMounted = [&](const QString &label, const QString &path) {
        if (path.isEmpty() || seen.contains(path))
            return;
        seen.insert(path);
        devices.append({label.isEmpty() ? path : label, path, true});
        deviceVolumes.append(Fm::Volume{nullptr, false});
    };

    // The engine's volumes: a mounted one is a place to go, an unmounted one is
    // a disk that is mounted when it is clicked.
    if (volumes_) {
        for (const Fm::Volume &volume : volumes_->volumes()) {
            const QString name = QString::fromUtf8(volume.name().get());
            const Fm::GMountPtr mount = volume.mount();
            if (mount) {
                GFile *root = g_mount_get_root(mount.get());
                char *path = root ? g_file_get_path(root) : nullptr;
                if (path)
                    addMounted(name, QString::fromUtf8(path));
                g_free(path);
                if (root)
                    g_object_unref(root);
            } else if (volume.canMount()) {
                devices.append({name.isEmpty() ? QStringLiteral("قرص") : name, QString(), false});
                deviceVolumes.append(volume);
            }
        }
        for (const Fm::Mount &mount : volumes_->mounts())
            addMounted(QString::fromUtf8(mount.name().get()),
                       QString::fromUtf8(mount.root().toString().get()));
    }

    // And the kernel's own mount table, so a disk that is mounted outside GIO's
    // view still shows up. mountinfo is used rather than mounts because it says
    // whether a mount is a real filesystem root or a bind of a directory, and a
    // bind is not a device.
    static const QSet<QString> pseudo = {
        QStringLiteral("proc"), QStringLiteral("sysfs"), QStringLiteral("devtmpfs"),
        QStringLiteral("devpts"), QStringLiteral("tmpfs"), QStringLiteral("cgroup"),
        QStringLiteral("cgroup2"), QStringLiteral("pstore"), QStringLiteral("securityfs"),
        QStringLiteral("debugfs"), QStringLiteral("tracefs"), QStringLiteral("configfs"),
        QStringLiteral("fusectl"), QStringLiteral("mqueue"), QStringLiteral("hugetlbfs"),
        QStringLiteral("binfmt_misc"), QStringLiteral("ramfs"), QStringLiteral("autofs"),
        QStringLiteral("nsfs"), QStringLiteral("bpf"), QStringLiteral("squashfs"),
        QStringLiteral("overlay"), QStringLiteral("fuse.portal"), QStringLiteral("efivarfs"),
    };
    std::ifstream mountTable("/proc/self/mountinfo");
    std::string line;
    while (std::getline(mountTable, line)) {
        const QList<QByteArray> fields = QByteArray::fromStdString(line).simplified().split(' ');
        const int separator = fields.indexOf(QByteArrayLiteral("-"));
        if (separator < 5 || fields.size() < separator + 3)
            continue;
        const QString root = QString::fromUtf8(unescapeMountPath(fields.at(3)));
        const QString path = QString::fromUtf8(unescapeMountPath(fields.at(4)));
        const QString type = QString::fromUtf8(fields.at(separator + 1));
        const QString source = QString::fromUtf8(unescapeMountPath(fields.at(separator + 2)));
        if (root != QLatin1String("/") || pseudo.contains(type))
            continue;
        const bool blockDevice = source.startsWith(QLatin1String("/dev/"));
        const bool wherePeopleMount = path.startsWith(QLatin1String("/media/"))
            || path.startsWith(QLatin1String("/run/media/"))
            || path.startsWith(QLatin1String("/mnt/"));
        if (!blockDevice && !wherePeopleMount)
            continue;
        addMounted(path.section(QLatin1Char('/'), -1), path);
    }

    devices_ = devices;
    deviceVolumes_ = deviceVolumes;
    sidebar_->setDevices(devices);
}

void FileManagerWindow::mountDevice(int index)
{
    if (index < 0 || index >= devices_.size())
        return;
    const DeviceEntry entry = devices_.at(index);
    if (entry.mounted) {
        if (!entry.path.isEmpty())
            browseTo(pathFromString(entry.path));
        return;
    }
    if (index >= deviceVolumes_.size() || !deviceVolumes_.at(index))
        return;

    // The engine's mount operation, which is what asks for the password when
    // the disk wants one.
    const Fm::Volume volume = deviceVolumes_.at(index);
    auto *operation = new Fm::MountOperation(true, this);
    connect(operation, &Fm::MountOperation::finished, this,
            [this, operation, volume](GError *error) {
                if (error) {
                    QMessageBox box(QMessageBox::Warning, QStringLiteral("تركيب القرص"),
                                    QStringLiteral("تعذّر تركيب هذا القرص."),
                                    QMessageBox::Ok, this);
                    box.setInformativeText(QString::fromUtf8(error->message));
                    setWarningGlyph(&box);
                    styleLight(&box);
                    box.exec();
                } else {
                    updateDevices();
                    const Fm::GMountPtr mount = volume.mount();
                    if (mount) {
                        GFile *root = g_mount_get_root(mount.get());
                        char *path = root ? g_file_get_path(root) : nullptr;
                        if (path)
                            browseTo(pathFromString(QString::fromUtf8(path)));
                        g_free(path);
                        if (root)
                            g_object_unref(root);
                    }
                }
                operation->deleteLater();
            });
    operation->mount(volume.get());
}

// ---- tabs -------------------------------------------------------------------

void FileManagerWindow::syncCurrentTab()
{
    if (currentTab_ < 0 || currentTab_ >= tabs_.size())
        return;
    TabState &tab = tabs_[currentTab_];
    tab.history = history_;
    tab.index = historyIndex_;
    tab.search = nav_ ? nav_->searchText() : QString();
    updateTabBar();
}

QString FileManagerWindow::tabTitle(int index) const
{
    if (index < 0 || index >= tabs_.size())
        return QString();
    const TabState &tab = tabs_.at(index);
    const int position = tab.index >= 0 && tab.index < tab.history.size() ? tab.index : 0;
    if (tab.history.isEmpty())
        return QStringLiteral("الرئيسية");
    const Fm::FilePath &path = tab.history.at(position);
    // The folder's own name, as Windows labels a tab, and «الرئيسية» for home.
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    QString name = QString::fromUtf8(path.baseName().get());
    if (name.isEmpty() || QString::fromUtf8(path.toString().get()) == home)
        name = QStringLiteral("الرئيسية");
    return QFontMetrics(theme::arabicFont(tokens::fontPathField)).elidedText(
        name, Qt::ElideRight, 160);
}

void FileManagerWindow::updateTabBar()
{
    if (!tabBar_)
        return;
    tabBar_->blockSignals(true);
    while (tabBar_->count() > tabs_.size())
        tabBar_->removeTab(tabBar_->count() - 1);
    while (tabBar_->count() < tabs_.size())
        tabBar_->addTab(QString());
    for (int i = 0; i < tabs_.size(); ++i)
        tabBar_->setTabText(i, tabTitle(i));
    tabBar_->setCurrentIndex(currentTab_);
    tabBar_->setCurrentTab(currentTab_);
    tabBar_->setVisible(tabs_.size() > 1);
    tabBar_->blockSignals(false);
}

void FileManagerWindow::openTab(const Fm::FilePath &path)
{
    syncCurrentTab();
    tabs_.append(TabState{});
    currentTab_ = tabs_.size() - 1;
    history_.clear();
    historyIndex_ = -1;
    if (!nav_->searchText().isEmpty())
        nav_->setSearchText(QString());
    setSearchText(QString());
    browseTo(path.isValid() ? path : current_, true);
    updateTabBar();
}

void FileManagerWindow::openTabHere()
{
    openTab(current_);
}

void FileManagerWindow::closeCurrentTab()
{
    if (tabs_.size() <= 1) {
        close();
        return;
    }
    tabs_.removeAt(currentTab_);
    currentTab_ = qBound(0, currentTab_, tabs_.size() - 1);
    applyTab(currentTab_);
}

void FileManagerWindow::switchTab(int index)
{
    if (index < 0 || index >= tabs_.size() || index == currentTab_)
        return;
    syncCurrentTab();
    applyTab(index);
}

void FileManagerWindow::applyTab(int index)
{
    if (index < 0 || index >= tabs_.size())
        return;
    currentTab_ = index;
    const QString search = tabs_.at(index).search;
    history_ = tabs_.at(index).history;
    historyIndex_ = tabs_.at(index).index;
    if (history_.isEmpty()) {
        browseTo(Fm::FilePath::homeDir(), true);
    } else {
        const int position = qBound(0, historyIndex_, history_.size() - 1);
        historyIndex_ = position;
        browseTo(history_.at(position), false);
    }
    if (!search.isEmpty())
        setSearchText(search);
    updateTabBar();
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
    box->setWindowTitle(QStringLiteral("حذف نهائي"));
    // The count is a phrase, not a numeral in front of a fixed noun: «عنصر
    // واحد», «عنصرين», «3 عناصر», «11 عنصرًا». The forms are the accusative
    // ones because the phrase is the object of «حذف» here: the dual is
    // «عنصرين», not the nominative «عنصران» a subject would take.
    const sakhr::arabic::Counted itemForms{QStringLiteral("عنصر واحد"), QStringLiteral("عنصرين"),
                                           QStringLiteral("عناصر"), QStringLiteral("عنصرًا"),
                                           QStringLiteral("عنصر")};
    box->setText(QStringLiteral("هل تريد حذف %1 نهائيًا؟")
                     .arg(sakhr::arabic::counted(count, itemForms)));
    // The permanent-delete question says what actually happens: this file does NOT
    // go to the trash and cannot be brought back. It used to say it in Egyptian
    // colloquial, in the one dialog where a beginner most needs to be certain.
    box->setInformativeText(QStringLiteral("لن يُنقل إلى سلة المحذوفات، ولن يمكن استرجاعه."));
    box->addButton(QStringLiteral("حذف"), QMessageBox::DestructiveRole);
    QPushButton *cancel = box->addButton(QStringLiteral("إلغاء"), QMessageBox::RejectRole);
    // The safe button is the default one: a stray Enter must not delete.
    box->setDefaultButton(cancel);
    box->setEscapeButton(cancel);
    setWarningGlyph(box);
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
                        QStringLiteral("يوجد عنصر بالاسم نفسه في المجلد."), QMessageBox::Ok,
                        this);
        setWarningGlyph(&box);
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
                        QStringLiteral("تعذّر تغيير الاسم."), QMessageBox::Ok, this);
        if (error) {
            box.setInformativeText(QString::fromUtf8(error->message));
            g_error_free(error);
        }
        setWarningGlyph(&box);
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
                        QStringLiteral("تعذّر إنشاء المجلد هنا."), QMessageBox::Ok, this);
        if (error) {
            box.setInformativeText(QString::fromUtf8(error->message));
            g_error_free(error);
        }
        setWarningGlyph(&box);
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

QStringList FileManagerWindow::engineMenuEntries() const
{
    const Fm::FileInfoList files = selectedFileInfos();
    if (files.empty())
        return QStringList();
    Fm::FileMenu menu(files, files.front(), current_, true, QString(), nullptr);
    QStringList texts;
    for (const QAction *action : menu.actions()) {
        if (!action->isSeparator() && !action->text().isEmpty())
            texts.append(action->text());
    }
    return texts;
}

void FileManagerWindow::showContextMenu(const QPoint &globalPos)
{
    // On a file or a folder, the menu is the engine's: it brings open with,
    // compress and extract, properties, and the rest, wired to the same file
    // operations the shortcuts use. Its wording comes from libfm-qt's own
    // translations, which is why the l10n package is in the build.
    const Fm::FileInfoList files = selectedFileInfos();
    if (!files.empty()) {
        Fm::FileMenu engineMenu(files, files.front(), current_, true, QString(), this);
        engineMenu.setUseTrash(true);
        engineMenu.setConfirmDelete(false);
        engineMenu.setFileLauncher(&launcher_);
        engineMenu.setLayoutDirection(Qt::RightToLeft);
        engineMenu.setFont(theme::arabicFont(tokens::fontPathField));
        engineMenu.setStyleSheet(QStringLiteral(
            "QMenu { background: #f7f8f9; border: 1px solid #c2c6cb; border-radius: 5px;"
            "  padding: 4px; color: #33363a; }"
            "QMenu::item { padding: 6px 18px 6px 28px; border-radius: 5px; }"
            "QMenu::item:selected { background: #cfd3d8; color: #23262a; }"
            "QMenu::separator { height: 1px; background: #d5d8dc; margin: 4px 8px; }"));
        engineMenu.exec(globalPos);
        refresh();
        return;
    }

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
    // The engine reloads the folders a job touched when it finishes. Asking for
    // another reload from inside that same signal starts a second listing while
    // the first is still delivering its file infos, and libfm-qt's
    // Folder::onFileInfoFinished then reads through a null (seen under
    // AddressSanitizer as a SEGV at 0x20 in the engine, right after a trash).
    // So the reload is deferred one turn and only one is kept in flight.
    connect(operation, &Fm::FileOperation::finished, this, [this]() {
        if (reloadPending_)
            return;
        reloadPending_ = true;
        QTimer::singleShot(0, this, [this]() {
            reloadPending_ = false;
            refresh();
        });
    });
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
