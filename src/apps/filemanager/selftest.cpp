#include "selftest.h"

#include <QApplication>
#include <memory>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QTest>
#include <QUrl>

#include "core/volumemanager.h"
#include <QTimer>
#include <functional>

#include "chrome.h"
#include "ui/ink.h"
#include "core/filepath.h"
#include "filemanagerwindow.h"
#include "iconview.h"

namespace sakhr::fm {
namespace {

int failures = 0;

void check(bool ok, const QString &what, const QString &detail = QString())
{
    if (ok) {
        qInfo("ok   %s", qUtf8Printable(what));
        return;
    }
    ++failures;
    if (detail.isEmpty())
        qInfo("FAIL %s", qUtf8Printable(what));
    else
        qInfo("FAIL %s (%s)", qUtf8Printable(what), qUtf8Printable(detail));
}

bool waitUntil(const std::function<bool()> &condition, int timeoutMs = 6000)
{
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 25);
        if (condition())
            return true;
        QTest::qWait(15);
    }
    return condition();
}

void writeFile(const QString &path, const QByteArray &contents = QByteArrayLiteral("x\n"))
{
    QFile file(path);
    file.open(QIODevice::WriteOnly);
    file.write(contents);
    file.close();
}

QString homePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
}

Fm::FilePath pathOf(const QString &text)
{
    const QByteArray local = text.toUtf8();
    return Fm::FilePath::fromPathStr(local.constData());
}

// A file operation asks the folder to reload, and the reload resets the model,
// which drops the selection. Wait until the model has stopped resetting, so a
// selection made after this survives long enough to be acted on.
void settle(FileManagerWindow &window)
{
    QAbstractItemModel *model = window.iconView()->model();
    if (!model)
        return;
    int resets = 0;
    const auto connection = QObject::connect(model, &QAbstractItemModel::modelReset,
                                             [&resets]() { ++resets; });
    int last = -1;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 3000) {
        QTest::qWait(120);
        if (resets == last)
            break;
        last = resets;
    }
    QObject::disconnect(connection);
}

void focusView(FileManagerWindow &window)
{
    window.activateWindow();
    settle(window);
    window.iconView()->setFocus(Qt::OtherFocusReason);
}

// Selects an item and presses a key on the grid, retrying if the reload that
// follows an operation cleared the selection in between.
bool selectAndPress(FileManagerWindow &window, const QString &name, int key,
                    Qt::KeyboardModifiers modifiers = Qt::NoModifier,
                    const std::function<bool()> &worked = {})
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        settle(window);
        window.iconView()->selectFile(name);
        if (window.iconView()->selectionModel()->selectedIndexes().isEmpty())
            continue;
        QTest::keyClick(window.iconView(), static_cast<Qt::Key>(key), modifiers);
        if (!worked || worked())
            return true;
        QTest::qWait(200);
    }
    return false;
}

// Waits until the folder listing has arrived and the named item is in it.
bool listed(FileManagerWindow &window, const QString &name)
{
    return waitUntil([&window, &name]() { return window.itemNames().contains(name); });
}

void buildSandbox(const QString &root)
{
    const QString home = root + QStringLiteral("/home");
    for (const char *folder : {"Desktop", "Documents", "Downloads", "Pictures", "Music", "Videos"})
        QDir().mkpath(home + QLatin1Char('/') + QLatin1String(folder));
    QDir().mkpath(home + QStringLiteral("/أرشيف"));
    writeFile(home + QStringLiteral("/أرشيف/قديم.txt"));
    writeFile(home + QStringLiteral("/ملاحظات.txt"), "hello\n");
    writeFile(home + QStringLiteral("/دليل صخر.pdf"), "%PDF-1.4\n");
    writeFile(home + QStringLiteral("/سجل.txt"), "log\n");
}

} // namespace

int runSelfTest(const QString &root)
{
    // A watchdog, so a dialog that never gets an answer fails the run instead
    // of hanging it.
    QTimer watchdog;
    watchdog.setSingleShot(true);
    QObject::connect(&watchdog, &QTimer::timeout, []() {
        qInfo("FAIL the check did not finish in 70 seconds");
        ::exit(3);
    });
    watchdog.start(70000);

    // A path field's text sits at the physical right of its box. Qt mirrors
    // AlignRight to the visual left in a right-to-left layout, so this renders
    // the navigation bar's own field and looks at the pixels.
    {
        NavigationBar bar;
        bar.setLayoutDirection(Qt::RightToLeft);
        QLineEdit *field = bar.pathEdit();
        field->setLayoutDirection(Qt::RightToLeft);
        field->resize(240, 24);
        field->setText(QStringLiteral("/home/antar"));
        // The field's own frame and fill are ink too. Rendering it twice, with
        // the text and without, leaves only the text: the app's own paint and
        // the alignment it set are untouched.
        field->show();
        const QRect ink = sakhr::ui::inkChange(field, [field]() { field->clear(); });
        // The right edge is what settles it: a left-aligned path in a 240px
        // field ends around 100, and this short string cannot fill the width.
        check(ink.width() > 0 && ink.right() >= 225,
              QStringLiteral("the path field's text hugs the physical right (%1,%2)")
                  .arg(ink.left()).arg(ink.right()));
    }

    // Nothing in this check should leave a modal dialog up except the
    // Shift+Delete confirmation, which is answered where it is expected. If one
    // appears anywhere else, close it and say so, rather than hang.
    QTimer modalGuard;
    QObject::connect(&modalGuard, &QTimer::timeout, []() {
        QWidget *modal = QApplication::activeModalWidget();
        // The Shift+Delete confirmation is the one dialog this check expects,
        // and it is answered where it is raised.
        if (!modal || modal->windowTitle() == QStringLiteral("حذف نهائي"))
            return;
        qInfo("FAIL an unexpected dialog appeared: %s", qUtf8Printable(modal->windowTitle()));
        ++failures;
        if (auto *box = qobject_cast<QMessageBox *>(modal)) {
            if (box->buttons().isEmpty())
                box->close();
            else
                box->buttons().first()->click();
        }
    });
    modalGuard.start(400);

    buildSandbox(root);
    const QString home = homePath();

    FileManagerWindow window;
    window.resize(900, 560);
    window.show();
    window.activateWindow();
    QTest::qWaitForWindowExposed(&window);

    // 1. The engine listed the folder and the window shows it.
    check(listed(window, QStringLiteral("ملاحظات.txt")), "libfm-qt listed the home folder");
    check(window.currentPathString() == home, "the window opened at the home folder",
          window.currentPathString());
    check(window.displayPath() == QStringLiteral("الرئيسية"), "the path field says الرئيسية",
          window.displayPath());
    check(window.itemNames().contains(QStringLiteral("أرشيف")), "a folder appears in the grid");

    // 2. Ctrl+C in the window, then paste into another folder.
    focusView(window);
    window.iconView()->selectFile(QStringLiteral("ملاحظات.txt"));
    QTest::keyClick(window.iconView(), Qt::Key_C, Qt::ControlModifier);
    window.browseTo(pathOf(home + QStringLiteral("/أرشيف")));
    check(listed(window, QStringLiteral("قديم.txt")), "browsed into a subfolder");
    focusView(window);
    QTest::keyClick(window.iconView(), Qt::Key_V, Qt::ControlModifier);
    check(waitUntil([&]() { return QFileInfo::exists(home + QStringLiteral("/أرشيف/ملاحظات.txt")); }),
          "Ctrl+C then Ctrl+V copied the file", home);

    // 3. Ctrl+X moves it, into a folder that does not already hold a copy, so
    //    the engine has no conflict to ask about.
    check(listed(window, QStringLiteral("ملاحظات.txt")), "the pasted file shows up in the grid");
    focusView(window);
    check(selectAndPress(window, QStringLiteral("ملاحظات.txt"), Qt::Key_X, Qt::ControlModifier),
          "Ctrl+X on the selected file");
    window.goUp();
    check(waitUntil([&]() { return window.currentPathString() == home; }), "going up returned home");
    window.browseTo(pathOf(home + QStringLiteral("/Documents")));
    check(waitUntil([&]() { return window.currentPathString() == home + QStringLiteral("/Documents"); }),
          "browsed into Documents");
    focusView(window);
    QTest::keyClick(window.iconView(), Qt::Key_V, Qt::ControlModifier);
    check(waitUntil([&]() {
              return QFileInfo::exists(home + QStringLiteral("/Documents/ملاحظات.txt"))
                  && !QFileInfo::exists(home + QStringLiteral("/أرشيف/ملاحظات.txt"));
          }),
          "Ctrl+X then Ctrl+V moved the file");
    window.browseTo(pathOf(home));

    // 4. F2 renames in place.
    check(listed(window, QStringLiteral("ملاحظات.txt")), "the moved file is back in the grid");
    focusView(window);
    check(selectAndPress(window, QStringLiteral("ملاحظات.txt"), Qt::Key_F2, Qt::NoModifier,
                         [&window]() { return window.renameInProgress(); }),
          "F2 opened the inline name box");
    if (QLineEdit *editor = window.iconView()->renameEditor()) {
        editor->setText(QStringLiteral("ملاحظات-٢.txt"));
        QTest::keyClick(editor, Qt::Key_Return);
    }
    check(waitUntil([&]() {
              return QFileInfo::exists(home + QStringLiteral("/ملاحظات-٢.txt"))
                  && !QFileInfo::exists(home + QStringLiteral("/ملاحظات.txt"));
          }),
          "F2 renamed the file on disk");

    // 5. Ctrl+Shift+N makes a folder.
    focusView(window);
    QTest::keyClick(&window, Qt::Key_N, Qt::ControlModifier | Qt::ShiftModifier);
    check(waitUntil([&]() { return QFileInfo(home + QStringLiteral("/مجلد جديد")).isDir(); }),
          "Ctrl+Shift+N created a new folder");
    if (window.renameInProgress())
        window.iconView()->cancelRename();

    // 6. Delete goes to the trash, and the trash keeps it.
    writeFile(home + QStringLiteral("/للحذف.txt"));
    check(listed(window, QStringLiteral("للحذف.txt")), "the file to delete is listed");
    focusView(window);
    window.iconView()->selectFile(QStringLiteral("للحذف.txt"));
    QTest::keyClick(window.iconView(), Qt::Key_Delete);
    const QString trash = home + QStringLiteral("/.local/share/Trash/files/للحذف.txt");
    check(waitUntil([&]() { return QFileInfo::exists(trash); }), "Delete moved the file to the trash",
          trash);
    check(!QFileInfo::exists(home + QStringLiteral("/للحذف.txt")), "the trashed file left the folder");

    // 7. Shift+Delete asks first, then deletes for good.
    writeFile(home + QStringLiteral("/نهائي.txt"));
    check(listed(window, QStringLiteral("نهائي.txt")), "the file to delete for good is listed");
    focusView(window);
    window.iconView()->selectFile(QStringLiteral("نهائي.txt"));
    // The confirmation is a modal dialog, so it is answered from a timer that
    // fires inside its own event loop: the real dialog, the real button.
    // Owned by the lambda, not by this frame: if the dialog never opens the
    // timer still fires, and a reference into a dead stack frame is a crash
    // waiting for a slow machine.
    auto asked = std::make_shared<bool>(false);
    QTimer::singleShot(300, [asked]() {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box)
            return;
        *asked = true;
        if (!box->buttons().isEmpty())
            box->buttons().first()->click();
    });
    QTest::keyClick(window.iconView(), Qt::Key_Delete, Qt::ShiftModifier);
    check(*asked, "Shift+Delete put up the confirmation");
    check(waitUntil([&]() { return !QFileInfo::exists(home + QStringLiteral("/نهائي.txt")); }),
          "Shift+Delete removed the file for good");
    check(!QFileInfo::exists(home + QStringLiteral("/.local/share/Trash/files/نهائي.txt")),
          "the permanently deleted file did not land in the trash");

    // 8. F5 sees a file that arrived behind the window's back.
    writeFile(home + QStringLiteral("/جديد.txt"));
    focusView(window);
    QTest::keyClick(&window, Qt::Key_F5);
    check(listed(window, QStringLiteral("جديد.txt")), "F5 refreshed the folder");

    // 9. Ctrl+F searches the folder it is in.
    focusView(window);
    QTest::keyClick(&window, Qt::Key_F, Qt::ControlModifier);
    check(QApplication::focusWidget() == window.navigation()->searchEdit(),
          "Ctrl+F put the cursor in the search box");
    window.navigation()->searchEdit()->setText(QStringLiteral("جديد.txt"));
    check(waitUntil([&]() { return window.itemCount() == 1; }), "the search hid everything else",
          QString::number(window.itemCount()));
    window.navigation()->searchEdit()->clear();
    check(waitUntil([&]() { return window.itemCount() > 3; }), "clearing the search shows the folder again");

    // 10. Back and forward walk the history the window kept.
    window.browseTo(pathOf(home + QStringLiteral("/أرشيف")));
    check(listed(window, QStringLiteral("قديم.txt")), "browsed into the subfolder again");
    window.goBack();
    check(waitUntil([&]() { return window.currentPathString() == home; }), "back returns home");
    window.goForward();
    check(waitUntil([&]() { return window.currentPathString() == home + QStringLiteral("/أرشيف"); }),
          "forward returns to the subfolder");

    // 11. Tabs keep their own folder, history and search.
    window.browseTo(pathOf(home + QStringLiteral("/أرشيف")));
    check(listed(window, QStringLiteral("قديم.txt")), "the first tab is in أرشيف");
    QTest::keyClick(&window, Qt::Key_T, Qt::ControlModifier);
    check(waitUntil([&]() { return window.tabCount() == 2; }), "Ctrl+T opened a second tab");
    window.browseTo(pathOf(home + QStringLiteral("/Documents")));
    check(window.currentTab() == 1, "the second tab is the one in front",
          QString::number(window.currentTab()));
    QTest::keyClick(&window, Qt::Key_W, Qt::ControlModifier);
    check(waitUntil([&]() { return window.tabCount() == 1; }), "Ctrl+W closed the tab");
    check(waitUntil([&]() { return window.currentPathString() == home + QStringLiteral("/أرشيف"); }),
          "the first tab kept its own folder", window.currentPathString());

    // 12. A drop on a folder icon goes into that folder, not the one on screen.
    window.browseTo(pathOf(home));
    writeFile(home + QStringLiteral("/للسحب.txt"));
    check(listed(window, QStringLiteral("للسحب.txt")), "the file to drag is listed");
    // The model can reset between looking the folder up and dropping on it, so
    // the pair is retried rather than assumed.
    const QUrl dragged = QUrl::fromLocalFile(home + QStringLiteral("/للسحب.txt"));
    bool dropped = false;
    for (int attempt = 0; attempt < 8 && !dropped; ++attempt) {
        settle(window);
        dropped = window.iconView()->dropUrlsOn(window.iconView()->indexOfFile(QStringLiteral("أرشيف")),
                                                {dragged}, Qt::MoveAction);
        if (!dropped)
            QTest::qWait(150);
    }
    check(dropped, "the folder icon took the drop");
    check(waitUntil([&]() {
              return QFileInfo::exists(home + QStringLiteral("/أرشيف/للسحب.txt"))
                  && !QFileInfo::exists(home + QStringLiteral("/للسحب.txt"));
          }),
          "dropping on a folder moved the file into it");

    // 13. The devices list is the engine's own mounts.
    int engineMounts = 0;
    if (const auto volumes = Fm::VolumeManager::globalInstance()) {
        for (const Fm::Mount &mount : volumes->mounts()) {
            const QString path = QString::fromUtf8(mount.root().toString().get());
            if (!path.isEmpty() && path != QLatin1String("/"))
                ++engineMounts;
        }
    }
    check(window.sidebar()->deviceCount() >= 1 + engineMounts,
          "the sidebar lists the local disk and every mount the engine reports",
          QStringLiteral("sidebar %1, engine %2").arg(window.sidebar()->deviceCount()).arg(engineMounts));
    check(window.sidebar()->devicePath(0) == QStringLiteral("/"),
          "the local disk is the root of the filesystem", window.sidebar()->devicePath(0));

    // 14. The context menu on a selection is the engine's own.
    focusView(window);
    window.iconView()->selectFile(QStringLiteral("سجل.txt"));
    const QStringList entries = window.engineMenuEntries();
    check(entries.size() >= 4, "the engine built a context menu for the selection",
          QStringLiteral("%1 entries").arg(entries.size()));
    check(entries.filter(QStringLiteral("خصائص")).size() + entries.filter(QStringLiteral("Properties")).size() > 0,
          "the engine menu carries the properties entry", entries.join(QStringLiteral(" | ")));

    // 15. Opening a file goes to the desktop's default application. A handler
    //     is installed for text/plain inside the sandbox, so the launch can be
    //     seen: it leaves a marker file.
    const QString dataHome = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    const QString configHome = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QDir().mkpath(dataHome + QStringLiteral("/applications"));
    QDir().mkpath(configHome);
    const QString handler = dataHome + QStringLiteral("/sakhr-open-marker.sh");
    writeFile(handler, QStringLiteral("#!/bin/sh\ntouch \"$HOME/opened-marker\"\n").toUtf8());
    QFile::setPermissions(handler, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    const QString desktopEntry =
        QStringLiteral("[Desktop Entry]\nType=Application\nName=Sakhr marker\nExec=") + handler
        + QStringLiteral(" %f\nMimeType=text/plain;\n");
    writeFile(dataHome + QStringLiteral("/applications/sakhr-marker.desktop"),
              desktopEntry.toUtf8());
    writeFile(configHome + QStringLiteral("/mimeapps.list"),
              QByteArrayLiteral("[Default Applications]\ntext/plain=sakhr-marker.desktop;\n"));

    window.browseTo(pathOf(home));
    check(listed(window, QStringLiteral("سجل.txt")), "home again before the launch check");
    focusView(window);
    window.iconView()->selectFile(QStringLiteral("سجل.txt"));
    QTest::keyClick(window.iconView(), Qt::Key_Return);
    check(waitUntil([&]() { return QFileInfo::exists(home + QStringLiteral("/opened-marker")); }, 8000),
          "opening a file reached its default application");

    qInfo("---- %d failure(s) ----", failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::fm
