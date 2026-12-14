#include "trashwindow.h"

#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QDirIterator>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>

#include "core/arabiccount.h"
#include "core/theme.h"
#include "core/panetokens.h"
#include "ui/tokens.h"

namespace sakhr {

namespace {

// The two directories the standard defines, beside the trash root.
QString filesDir() { return TrashWindow::trashRoot() + QStringLiteral("/files"); }
QString infoDir() { return TrashWindow::trashRoot() + QStringLiteral("/info"); }

// A .trashinfo is an ini file with a Path= and a DeletionDate=. The path is
// percent-encoded, which is what QUrl decodes; reading it with a regex instead
// would break on a file name with a space in it.
QString readInfoValue(const QString &infoPath, const QString &key)
{
    QFile file(infoPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine();
        if (line.startsWith(key + QLatin1Char('=')))
            return line.mid(key.size() + 1).trimmed();
    }
    return QString();
}

} // namespace

QString TrashWindow::trashRoot()
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    return data + QStringLiteral("/Trash");
}

QVector<TrashEntry> TrashWindow::readEntries()
{
    QVector<TrashEntry> entries;
    QDir dir(filesDir());
    if (!dir.exists())
        return entries;
    const QFileInfoList items =
        dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &item : items) {
        TrashEntry entry;
        entry.name = item.fileName();
        const QString info = infoDir() + QLatin1Char('/') + entry.name + QStringLiteral(".trashinfo");
        const QString encoded = readInfoValue(info, QStringLiteral("Path"));
        entry.originalPath = encoded.isEmpty() ? QString() : QUrl::fromPercentEncoding(encoded.toUtf8());
        entry.deletedAt = readInfoValue(info, QStringLiteral("DeletionDate"));
        entries.append(entry);
    }
    return entries;
}

int TrashWindow::itemCount()
{
    QDir dir(filesDir());
    if (!dir.exists())
        return 0;
    return dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System).size();
}

QString TrashWindow::stateLine()
{
    const QVector<TrashEntry> entries = readEntries();
    QStringList parts;
    for (const TrashEntry &entry : entries) {
        parts.append(entry.name + QLatin1Char('@')
                     + (entry.originalPath.isEmpty() ? QStringLiteral("unknown")
                                                     : entry.originalPath));
    }
    return QStringLiteral("trash_root=%1 trash_items=%2 trash_entries=%3")
        .arg(trashRoot())
        .arg(entries.size())
        .arg(parts.isEmpty() ? QStringLiteral("none") : parts.join(QLatin1Char(',')));
}

TrashWindow::TrashWindow(QWidget *parent)
    : FrameWindow(QStringLiteral("سلة المحذوفات — صخر"), parent)
{
    setMinimumSize(560, 420);

    auto *outer = new QVBoxLayout(contentArea());
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto *head = new QWidget(contentArea());
    // The header paints its own fill: the window is a frameless top-level, so an
    // unfilled child shows the desktop through it, and dark text on the black
    // desktop is a status line nobody can read.
    head->setAutoFillBackground(true);
    {
        QPalette headPalette = head->palette();
        headPalette.setColor(QPalette::Window, ui::tokens::winBg);
        head->setPalette(headPalette);
    }
    auto *headLine = new QHBoxLayout(head);
    headLine->setContentsMargins(pane::panePaddingH, 10, pane::panePaddingH, 6);
    m_status = new QLabel(head);
    m_status->setFont(theme::arabicFont(12, QFont::DemiBold));
    m_status->setStyleSheet(QStringLiteral("color: %1;").arg(ui::tokens::winText.name()));
    headLine->addWidget(m_status);
    headLine->addStretch(1);
    outer->addWidget(head);

    m_list = new QListWidget(contentArea());
    m_list->setFont(theme::arabicFont(12));
    m_list->setAlternatingRowColors(false);
    m_list->setStyleSheet(QStringLiteral(
                              "QListWidget { background: %1; border: 1px solid %2; }"
                              "QListWidget::item { padding: 6px; }"
                              "QListWidget::item:selected { background: %3; color: %4; }")
                              .arg(ui::tokens::fieldBg.name(),
                                   ui::tokens::fieldBorder.name(),
                                   ui::tokens::sidebarItemSelectedBg.name(),
                                   ui::tokens::sidebarItemSelectedFg.name()));
    connect(m_list, &QListWidget::itemSelectionChanged, this, &TrashWindow::updateButtons);
    outer->addWidget(m_list, 1);

    auto *foot = new QWidget(contentArea());
    auto *footLine = new QHBoxLayout(foot);
    footLine->setContentsMargins(pane::panePaddingH, 8, pane::panePaddingH, 10);
    footLine->setSpacing(8);
    m_restore = new QPushButton(QStringLiteral("استرجاع"), foot);
    m_empty = new QPushButton(QStringLiteral("إفراغ سلة المحذوفات"), foot);
    // The font first, then the width measured in that font: measuring before the
    // font is set measures the default one and sizes the button for text that is
    // not what it draws.
    for (QPushButton *button : {m_restore, m_empty})
        button->setFont(theme::arabicFont(12));
    for (QPushButton *button : {m_restore, m_empty}) {
        // The button's own text, in its own font, plus room on both sides. The
        // frame showed «إفراغ سلة المهملات» overflowing its button and crossing the
        // border: the row's layout squeezed a button that had no minimum, and a
        // fixed width guessed here would break the moment the label or the font
        // changed. This is the label measured, not a number typed.
        const int textWidth = button->fontMetrics().horizontalAdvance(button->text());
        button->setMinimumWidth(textWidth + 28);
        button->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
    }
    connect(m_restore, &QPushButton::clicked, this, &TrashWindow::restoreSelected);
    connect(m_empty, &QPushButton::clicked, this, &TrashWindow::emptyTrash);
    footLine->addWidget(m_restore);
    footLine->addWidget(m_empty);
    footLine->addStretch(1);
    outer->addWidget(foot);

    // The keyboard, because a window a person has to aim a mouse at is a window
    // that gets used once. Return puts the selected item back where it came
    // from, which is the one thing this window is for; Ctrl+Delete empties it,
    // with the question the button asks.
    auto *restoreKey = new QShortcut(QKeySequence(Qt::Key_Return), this);
    restoreKey->setContext(Qt::WindowShortcut);
    connect(restoreKey, &QShortcut::activated, this, &TrashWindow::restoreSelected);
    auto *restoreEnter = new QShortcut(QKeySequence(Qt::Key_Enter), this);
    restoreEnter->setContext(Qt::WindowShortcut);
    connect(restoreEnter, &QShortcut::activated, this, &TrashWindow::restoreSelected);
    auto *emptyKey = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Delete")), this);
    emptyKey->setContext(Qt::WindowShortcut);
    connect(emptyKey, &QShortcut::activated, this, &TrashWindow::emptyTrash);

    theme::applyLayoutDirection(this);
    reload();

    // Watched, so the window shows the trash as it is rather than as it was when
    // it opened. Both directories, because an item is a file in one and a
    // .trashinfo in the other, and the parent, because the trash directory itself
    // may not exist until the first delete creates it.
    m_watch = new QFileSystemWatcher(this);
    connect(m_watch, &QFileSystemWatcher::directoryChanged, this,
            &TrashWindow::onTrashDirChanged);
    m_refresh = new QTimer(this);
    m_refresh->setSingleShot(true);
    m_refresh->setInterval(200);
    connect(m_refresh, &QTimer::timeout, this, &TrashWindow::reload);
    watchTrashDirs();
}

bool TrashWindow::event(QEvent *event)
{
    if (event->type() == QEvent::WindowActivate || event->type() == QEvent::Show) {
        watchTrashDirs();
        reload();
    }
    return FrameWindow::event(event);
}

void TrashWindow::watchTrashDirs()
{
    const QString data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QStringList wanted{filesDir(), infoDir(), data};
    const QStringList already = m_watch->directories();
    for (const QString &dir : wanted) {
        if (dir.isEmpty() || already.contains(dir))
            continue;
        if (QFileInfo::exists(dir))
            m_watch->addPath(dir);
    }
}

void TrashWindow::onTrashDirChanged()
{
    // A delete writes a file and an .trashinfo, so the change arrives as several
    // signals a few milliseconds apart. One reload after the last of them, or the
    // list is rebuilt three times for one file.
    if (!m_refresh->isActive())
        m_refresh->start();
    // A directory that was removed and recreated is no longer watched.
    watchTrashDirs();
}

void TrashWindow::reload()
{
    m_list->clear();
    const QVector<TrashEntry> entries = readEntries();
    for (const TrashEntry &entry : entries) {
        // The name the person deleted, and where it came from: the second half
        // is the only thing that says which of two files with the same name this
        // is, and it is what the restore writes back to.
        QString text = entry.name;
        if (!entry.originalPath.isEmpty())
            text += QStringLiteral("    ← ") + entry.originalPath;
        else
            text += QStringLiteral("    ← مكانه الأصلي غير معروف");
        auto *item = new QListWidgetItem(text, m_list);
        item->setData(Qt::UserRole, entry.name);
        item->setToolTip(entry.deletedAt.isEmpty()
                             ? entry.originalPath
                             : QStringLiteral("حُذف في %1\nمن %2").arg(entry.deletedAt, entry.originalPath));
    }
    // The first item is selected, so Return has something to put back the
    // moment the window opens.
    if (m_list->count() > 0)
        m_list->setCurrentRow(0);
    // One action, one name: the window's title, the desktop tile and the file
    // manager's sidebar all say «سلة المحذوفات», and this line said «المهملات» in
    // both of its states. Only the name changes here.
    // The count is a phrase, not a numeral in front of a fixed noun. The forms
    // are the nominative ones because the phrase is a subject here («عنصران في
    // سلة المحذوفات»); the empty question below takes the accusative ones
    // because there it is the object of «حذف».
    const arabic::Counted itemForms{QStringLiteral("عنصر واحد"), QStringLiteral("عنصران"),
                                    QStringLiteral("عناصر"), QStringLiteral("عنصرًا"),
                                    QStringLiteral("عنصر")};
    m_status->setText(entries.isEmpty()
                          ? QStringLiteral("سلة المحذوفات فارغة")
                          : arabic::counted(static_cast<int>(entries.size()), itemForms)
                                + QStringLiteral(" في سلة المحذوفات"));
    updateButtons();
}

void TrashWindow::updateButtons()
{
    const bool hasSelection = m_list->currentItem() != nullptr;
    const bool hasItems = m_list->count() > 0;
    m_restore->setEnabled(hasSelection);
    m_empty->setEnabled(hasItems);
}

void TrashWindow::restoreSelected()
{
    QListWidgetItem *item = m_list->currentItem();
    if (!item)
        return;
    const QString name = item->data(Qt::UserRole).toString();
    const QString info = infoDir() + QLatin1Char('/') + name + QStringLiteral(".trashinfo");
    const QString encoded = readInfoValue(info, QStringLiteral("Path"));
    const QString target = encoded.isEmpty() ? QString() : QUrl::fromPercentEncoding(encoded.toUtf8());
    if (target.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("استرجاع"),
                             QStringLiteral("مكان الملف الأصلي غير معروف، فتعذّر استرجاعه."));
        return;
    }
    const QString source = filesDir() + QLatin1Char('/') + name;
    QDir().mkpath(QFileInfo(target).absolutePath());
    if (!QFile::rename(source, target)) {
        QMessageBox::warning(this, QStringLiteral("استرجاع"),
                             QStringLiteral("تعذّر استرجاع الملف إلى %1").arg(target));
        return;
    }
    QFile::remove(info);
    reload();
}

void TrashWindow::emptyTrash()
{
    if (m_list->count() == 0)
        return;
    // Yes is the default button: the question was reached by asking for the
    // empty, so Return is the answer, and Escape is the way out.
    // The count is a phrase, not a numeral in front of a fixed noun: «عنصر واحد»,
    // «عنصرين», «3 عناصر», «11 عنصرًا». The forms are the accusative ones because
    // the phrase is the object of «حذف» here - the dual is «عنصرين», not the
    // nominative «عنصران» the store's forms carry for a subject.
    const arabic::Counted itemForms{QStringLiteral("عنصر واحد"), QStringLiteral("عنصرين"),
                                    QStringLiteral("عناصر"), QStringLiteral("عنصرًا"),
                                    QStringLiteral("عنصر")};
    QMessageBox question(QMessageBox::Question, QStringLiteral("إفراغ سلة المحذوفات"),
                         QStringLiteral("سيتم حذف %1 نهائيًا. لا يمكن التراجع بعد ذلك.")
                             .arg(arabic::counted(m_list->count(), itemForms)),
                         QMessageBox::Yes | QMessageBox::No, this);
    question.setDefaultButton(QMessageBox::Yes);
    question.button(QMessageBox::Yes)->setText(QStringLiteral("إفراغ"));
    question.button(QMessageBox::No)->setText(QStringLiteral("إلغاء"));
    if (question.exec() != QMessageBox::Yes)
        return;
    QDir files(filesDir());
    const QFileInfoList items = files.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot
                                                    | QDir::Hidden | QDir::System);
    for (const QFileInfo &item : items) {
        if (item.isDir() && !item.isSymLink())
            QDir(item.absoluteFilePath()).removeRecursively();
        else
            QFile::remove(item.absoluteFilePath());
    }
    QDir infos(infoDir());
    const QFileInfoList meta = infos.entryInfoList(QDir::Files | QDir::Hidden);
    for (const QFileInfo &file : meta)
        QFile::remove(file.absoluteFilePath());
    reload();
}

} // namespace sakhr
