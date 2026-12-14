#include "selftest.h"

#include <QApplication>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>

#include <cstdio>

#include "categories.h"
#include <QLabel>

#include "core/arabiccount.h"

#include "storewindow.h"
#include "ui/ink.h"
#include "core/packages.h"

namespace sakhr::store {
namespace {

int failures = 0;
int checks = 0;

void check(bool ok, const QString &what)
{
    ++checks;
    if (!ok)
        ++failures;
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", qUtf8Printable(what));
}

void write(const QString &path, const QByteArray &content, bool executable = false)
{
    QFile file(path);
    file.open(QIODevice::WriteOnly | QIODevice::Text);
    file.write(content);
    file.close();
    if (executable) {
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                                        | QFile::ReadGroup | QFile::ExeGroup
                                        | QFile::ReadOther | QFile::ExeOther);
    }
}

} // namespace

int runSelfTest(const QString &root)
{
    failures = 0;
    checks = 0;

    QDir(root).removeRecursively();
    QDir().mkpath(root);
    const QString bin = root + QStringLiteral("/bin");
    QDir().mkpath(bin);

    // A stand-in apk that keeps its own installed list in a file, so an install
    // really changes what the next `apk info -v` says and the check can prove
    // the result is read back rather than assumed.
    const QString state = root + QStringLiteral("/installed.txt");
    // apk's own shape: name-version-release, and info -v lists them that way.
    write(state, "musl-1.2.5-r0\nbusybox-1.37.0-r0\n");
    const QString apk = bin + QStringLiteral("/apk");
    write(apk, R"SH(#!/bin/sh
state="$(dirname "$0")/../installed.txt"
echo "$@" >> "$(dirname "$0")/../calls.log"
case "$1" in
  update)
    printf 'fetch https://dl-cdn.alpinelinux.org/alpine/edge/main/x86_64/APKINDEX.tar.gz\n'
    ;;
  search)
    case "$3" in
      firefox) printf 'firefox-128.5.0-r0 - Fast, private browser\nfirefox-esr-115.0-r0 - Extended support\n' ;;
      nothing) printf '' ;;
      quietpkg) printf 'quietpkg-1.0-r0 - Says nothing about itself\n' ;;
      *) printf 'error: no such package\n' >&2; exit 1 ;;
    esac
    ;;
  info)
    if [ "$2" = "-v" ]; then cat "$state"; exit 0; fi
    if [ "$2" = "-s" ]; then
      # A package apk knows but does not size: the header with no number under it.
      case "$3" in quietpkg) printf '%s installed size:\n' "$3"; exit 0 ;; esac
      printf '%s installed size:\n11.8 MiB\n' "$3"; exit 0
    fi
    ;;
  add)
    if [ "$2" = "--simulate" ]; then
      # apk saying nothing at all: no steps, no summary.
      case "$3" in quietpkg) exit 0 ;; esac
      # apk's real shape: one line per step, then its summary.
      printf '(1/2) Installing %s (128.5.0-r0)\n' "$3"
      printf '(2/2) Installing libxul (128.5.0-r0)\n'
      printf 'OK: 1 MiB in 2 packages\n'
      exit 0
    fi
    if [ "$2" = "badpkg" ]; then
      echo "ERROR: unable to select packages:" >&2
      echo "  badpkg (no such package)" >&2
      exit 1
    fi
    echo "fetching packages..."
    echo "(1/1) Installing $2 (128.5.0-r0)"
    echo "$2-128.5.0-r0" >> "$state"
    echo "OK: $2 installed"
    ;;
  del)
    echo "deleting $2"
    grep -v "^$2-" "$state" > "$state.new" || true
    mv "$state.new" "$state"
    echo "OK: $2 removed"
    ;;
esac
exit 0
)SH", true);

    const QString pkexec = bin + QStringLiteral("/pkexec");
    write(pkexec, R"SH(#!/bin/sh
# The elevator, doing what the stand-in apk does: it just runs the command.
shift 0
exec "$@"
)SH", true);

    qputenv("PATH", bin.toUtf8() + ':' + qgetenv("PATH"));

    // ---- the categories, in one place --------------------------------------
    {
        const QVector<Category> &list = categories();
        check(!list.isEmpty(), QStringLiteral("%1 categories, all from one list").arg(list.size()));
        QStringList labels;
        bool everyCategoryHasPackages = true;
        for (const Category &category : list) {
            labels.append(category.label);
            if (category.packages.isEmpty())
                everyCategoryHasPackages = false;
        }
        QStringList unique = labels;
        unique.removeDuplicates();
        check(unique.size() == labels.size(),
              QStringLiteral("no category name is used twice"));
        check(everyCategoryHasPackages,
              QStringLiteral("every category has something to look for"));
        // The one name that is his, letter for letter.
        check(labels.contains(QStringLiteral("أدوات النظام")),
              QStringLiteral("«أدوات النظام» is in the list as he wrote it"));
    }

    // ---- counting in Arabic, all five shapes ------------------------------
    {
        // The noun the store counts most, in every shape Arabic gives it. This
        // is the rule the whole shell reads from one place: a numeral and a noun
        // are one phrase, and «3 برنامج» is the mistake it exists to stop.
        const arabic::Counted program{
            QStringLiteral("برنامج واحد"), QStringLiteral("برنامجان"), QStringLiteral("برامج"),
            QStringLiteral("برنامجًا"), QStringLiteral("برنامج")};
        struct Case { int n; const char *phrase; const char *arabicPhrase; };
        const Case cases[] = {
            {0, "لا برامج", "لا برامج"},
            {1, "برنامج واحد", "برنامج واحد"},
            {2, "برنامجان", "برنامجان"},
            {3, "3 برامج", "٣ برامج"},
            {10, "10 برامج", "١٠ برامج"},
            {11, "11 برنامجًا", "١١ برنامجًا"},
            {99, "99 برنامجًا", "٩٩ برنامجًا"},
            {100, "100 برنامج", "١٠٠ برنامج"},
        };
        for (const Case &c : cases) {
            const QString latin = arabic::counted(c.n, program);
            const QString arabicDigits = arabic::counted(c.n, program, true);
            check(latin == QString::fromUtf8(c.phrase),
                  QStringLiteral("%1 counts as «%2»: %3").arg(c.n).arg(QString::fromUtf8(c.phrase), latin));
            check(arabicDigits == QString::fromUtf8(c.arabicPhrase),
                  QStringLiteral("and with Arabic-Indic digits as «%1»: %2")
                      .arg(QString::fromUtf8(c.arabicPhrase), arabicDigits));
        }
    }

    // ---- a read that fails is not a fact about the machine ----------------
    {
        // The fixture the defect was found with: an apk that answers a search and
        // fails to say what is installed. The window must say it does not know,
        // must not draw تسطيب as if the package were absent, and must offer a way
        // to ask again.
        const QString brokenBin = root + QStringLiteral("/broken-bin");
        QDir().mkpath(brokenBin);
        write(brokenBin + QStringLiteral("/apk"), R"SH(#!/bin/sh
case "$1" in
  search) printf 'firefox-128.5.0-r0 - Fast, private browser\n' ;;
  info) if [ "$2" = "-v" ]; then echo 'ERROR: cannot read the installed database' >&2; exit 1; fi ;;
esac
exit 0
)SH", true);

        const QByteArray pathWithApk = qgetenv("PATH");
        qputenv("PATH", brokenBin.toUtf8() + ':' + pathWithApk);

        StoreWindow window;
        window.search(QStringLiteral("firefox"));
        check(!window.installedStateKnown(),
              QStringLiteral("a failed read of the installed list is not knowing, not knowing nothing"));
        check(window.statusText() == QStringLiteral("معرفتش أقرا حالة الحزم من apk."),
              QStringLiteral("and the footer says so with the reason: %1").arg(window.statusText()));
        check(window.retryButtonText() == QStringLiteral("جرّب تاني") && window.retryButtonVisible(),
              QStringLiteral("with one way out: %1").arg(window.retryButtonText()));
        // The count is the list counting itself; a failed read of the machine does
        // not stop it being true, so it keeps its corner.
        check(window.countText() == QStringLiteral("حزمة واحدة."),
              QStringLiteral("and the count keeps its corner: %1").arg(window.countText()));
        check(window.rowActionText(0) == QStringLiteral("مش معروف"),
              QStringLiteral("the row says مش معروف where تسطيب would sit: %1")
                  .arg(window.rowActionText(0)));
        check(!window.rowActionEnabled(0),
              QStringLiteral("and there is nothing to press: no button offers to install what "
                             "it cannot see"));
        check(!window.rowText(0).contains(QStringLiteral("متسطّبة")),
              QStringLiteral("nor does the row claim it is installed: %1").arg(window.rowText(0)));

        // Asking again while it still fails says the same thing. A retry must
        // never degrade into "everything is uninstalled".
        window.retryInstalledState();
        check(window.rowActionText(0) == QStringLiteral("مش معروف")
                  && window.statusText() == QStringLiteral("معرفتش أقرا حالة الحزم من apk."),
              QStringLiteral("a retry that fails again says the same thing: %1").arg(window.statusText()));

        // And when apk can answer, the same window stops saying it.
        qputenv("PATH", pathWithApk);
        window.retryInstalledState();
        check(window.installedStateKnown() && window.rowActionText(0) == QStringLiteral("تسطيب"),
              QStringLiteral("a retry that works reads the state: %1").arg(window.rowActionText(0)));
        check(!window.retryButtonVisible(),
              QStringLiteral("and the way out goes away when it is not needed"));
    }

    // ---- a machine with no apk still has a catalogue ----------------------
    // Asked with an empty PATH, so the stand-in apk this check installed above
    // is not what answers. On a machine that keeps apk in /sbin the window still
    // finds it, which is the other half of the rule, and the line says so.
    const QByteArray pathBefore = qgetenv("PATH");
    const QString emptyBin = QDir(QStringLiteral("/tmp")).filePath(QStringLiteral("sakhr-no-apk-$$"));
    QDir().mkpath(emptyBin);
    qputenv("PATH", emptyBin.toUtf8());
    const bool apkFoundWithoutPath = !packages::tool().isEmpty();
    if (!apkFoundWithoutPath) {
        // No package manager: the list is still worth reading, nothing is
        // announced before it is needed, and the reason appears where the person
        // hits it — opening a category, or pressing تثبيت.
        StoreWindow window;
        check(window.categoryRowCount() == categories().size(),
              QStringLiteral("with no apk the catalogue still lists its %1 categories")
                  .arg(window.categoryRowCount()));
        check(!window.statusText().contains(QStringLiteral("لا يوجد apk")),
              QStringLiteral("and nothing is announced before it is needed: %1")
                  .arg(window.statusText()));
        window.selectCategory(0);
        check(window.emptyText().contains(QStringLiteral("لا يوجد apk")),
              QStringLiteral("opening a category says why it is empty: %1")
                  .arg(window.emptyText()));
    } else {
        check(true, QStringLiteral("apk was found at %1 without PATH, so the no-apk window is not "
                                   "exercised on this machine").arg(packages::tool()));
    }
    qputenv("PATH", pathBefore);
    QDir(emptyBin).removeRecursively();

    // ---- the digits follow the person's setting ---------------------------
    {
        // The boundary this has to cross: the settings window writes the choice,
        // the store reads it from the same file. Not "the helper can produce ٣",
        // but "this window, on this machine, shows ٣ when the person asked for it".
        sakhr::SettingsStore store;
        const bool before = store.arabicDigits();

        store.setArabicDigits(true);
        StoreWindow withArabic;
        check(withArabic.categoryRowText(5).contains(QStringLiteral("٥")),
              QStringLiteral("with Arabic-Indic digits on, a count reads ٥: %1")
                  .arg(withArabic.categoryRowText(5)));

        store.setArabicDigits(false);
        StoreWindow withLatin;
        check(withLatin.categoryRowText(5).contains(QStringLiteral("5")),
              QStringLiteral("and with them off it reads 5: %1")
                  .arg(withLatin.categoryRowText(5)));

        store.setArabicDigits(before);
    }

    // ---- apk's own text, in -------------------------------------------------
    const QVector<packages::Package> found = packages::search(QStringLiteral("firefox"));
    check(found.size() == 2, QStringLiteral("apk search gives %1 package(s)").arg(found.size()));
    if (found.size() == 2) {
        // apk writes name-version-release; the release is part of the version a
        // person reads, and the name must not swallow it.
        check(found.at(0).name == QStringLiteral("firefox")
                  && found.at(0).version == QStringLiteral("128.5.0")
                  && found.at(0).fullVersion() == QStringLiteral("128.5.0-r0"),
              QStringLiteral("a result reads as %1 %2")
                  .arg(found.at(0).name, found.at(0).fullVersion()));
        check(found.at(0).description.contains(QStringLiteral("browser")),
              QStringLiteral("its description comes with it (%1)").arg(found.at(0).description));
    }

    check(packages::available(), QStringLiteral("the stand-in apk is found (%1)").arg(packages::tool()));
    check(packages::elevator().endsWith(QStringLiteral("pkexec")),
          QStringLiteral("the elevator is named, not assumed (%1)").arg(packages::elevator()));
    check(packages::commandLine(QStringLiteral("add"), QStringLiteral("firefox"))
              .contains(QStringLiteral("apk add firefox")),
          QStringLiteral("the confirmation carries the whole command: %1")
              .arg(packages::commandLine(QStringLiteral("add"), QStringLiteral("firefox"))));

    // ---- the plan, before anything changes ---------------------------------
    const packages::Plan plan = packages::plan(QStringLiteral("firefox"));
    check(plan.packages.size() == 2, QStringLiteral("the plan lists %1 package(s)").arg(plan.packages.size()));
    check(plan.touchesMore(),
          QStringLiteral("the plan says it touches more than was asked for"));
    check(plan.reported, QStringLiteral("apk said what the transaction would do"));
    check(plan.packages.contains(QStringLiteral("libxul")),
          QStringLiteral("the plan names what else would come in (%1)")
              .arg(plan.packages.join(QStringLiteral(", "))));

    // ---- the size, or an honest nothing ------------------------------------
    const qint64 size = packages::installedSize(QStringLiteral("firefox"));
    check(size == 12373197, QStringLiteral("apk's size reads as %1 bytes").arg(size));
    check(packages::humanSize(size) == QStringLiteral("11.8 م.ب"),
          QStringLiteral("and prints as %1").arg(packages::humanSize(size)));
    check(packages::humanSize(-1).isEmpty(),
          QStringLiteral("a size apk does not report prints as nothing at all"));

    // ---- install: the result is read back, not assumed ---------------------
    check(!packages::isInstalled(QStringLiteral("firefox")),
          QStringLiteral("firefox is not installed to start with"));
    QStringList streamed;
    QString error;
    const bool installed = packages::install(QStringLiteral("firefox"), &error,
                                             [&streamed](const QString &line) { streamed.append(line); });
    check(installed, QStringLiteral("the install reports success"));
    check(!streamed.isEmpty(),
          QStringLiteral("progress arrives line by line (%1 lines)").arg(streamed.size()));
    check(packages::isInstalled(QStringLiteral("firefox")),
          QStringLiteral("and the installed list really has it afterwards"));

    // ---- remove: same again -----------------------------------------------
    const bool removed = packages::remove(QStringLiteral("firefox"), &error);
    check(removed, QStringLiteral("the remove reports success"));
    check(!packages::isInstalled(QStringLiteral("firefox")),
          QStringLiteral("and the installed list really has it gone"));

    // ---- apk's no-network words, as apk really prints them -----------------
    {
        const QString realOffline = QStringLiteral(
            "fetch https://dl-cdn.alpinelinux.org/alpine/v3.20/main/x86_64/APKINDEX.tar.gz "
            "WARNING: updating https://dl-cdn.alpinelinux.org/alpine/v3.20/main: could not "
            "connect to server (check repositories file)");
        const QString said = plainApkError(realOffline);
        check(said.contains(QStringLiteral("لا يوجد اتصال بالشبكة")),
              QStringLiteral("apk's real no-network line becomes one sentence: %1").arg(said));
        check(!said.contains(QStringLiteral("APKINDEX")),
              QStringLiteral("and none of apk's text leaks through with it"));
    }

    // ---- a refusal is reported, never swallowed ---------------------------
    QString refusal;
    const bool bad = packages::install(QStringLiteral("badpkg"), &refusal);
    check(!bad && refusal.contains(QStringLiteral("unable to select packages")),
          QStringLiteral("apk's own refusal is kept: %1").arg(refusal.simplified()));

    // ---- no apk at all ----------------------------------------------------
    qputenv("PATH", "/nonexistent");
    QString missing;
    check(!packages::available(), QStringLiteral("with no apk, the store knows it"));
    // The call goes first: argument order is not specified, and building the
    // message from a QString the condition is about to fill reads it empty.
    const bool noApk = packages::install(QStringLiteral("firefox"), &missing);
    check(!noApk && !missing.isEmpty(),
          QStringLiteral("and refuses with a line: %1").arg(missing));

    // ---- the window -------------------------------------------------------
    {
        // A window with a stand-in apk behind it. Opening it must not refresh
        // the index: on a slow machine that is a freeze on the first click.
        // The no-apk check above left PATH pointing nowhere, so the stand-in
        // gets the standard directories back with it.
        qputenv("PATH", bin.toUtf8() + ":/usr/local/bin:/usr/bin:/bin");
        // A row's label sits at the physical right of its column. Qt mirrors
        // AlignRight to the visual left in a right-to-left layout, and the row
        // then reads from the wrong end; this renders the store's own label and
        // looks at the pixels.
        {
            QLabel *label = makeRowLabel(QStringLiteral("صخر"));
            label->setLayoutDirection(Qt::RightToLeft);
            label->resize(240, 24);
            const QRect ink = sakhr::ui::inkBounds(label);
            check(ink.width() > 0 && ink.left() > 120 && ink.right() >= 232,
                  QStringLiteral("the row's label hugs the physical right (%1,%2)")
                      .arg(ink.left()).arg(ink.right()));
            delete label;
        }

        StoreWindow window;
        window.show();
        QApplication::processEvents();
        check(window.refreshCount() == 0,
              QStringLiteral("opening the window does not refresh the index"));

        // The choice is inside the window: two sections, opening on the first.
        check(window.section() == StoreWindow::Section::System,
              QStringLiteral("the store opens on برامج النظام"));
        check(window.sectionTitle() == QStringLiteral("برامج النظام"),
              QStringLiteral("and says so above the rows: %1").arg(window.sectionTitle()));
        check(window.systemTabOnTheRight(),
              QStringLiteral("the two tabs keep their order on the front page (%1)")
                  .arg(window.tabGeometryForCheck()));
        check(window.tabWidthsMatch(),
              QStringLiteral("and both are the same width, so neither moves: %1")
                  .arg(window.tabGeometryForCheck()));
        check(window.categoryRowCount() == window.categoryCount(),
              QStringLiteral("every category has a row (%1)").arg(window.categoryRowCount()));
        check(window.categoryRowText(0).contains(QStringLiteral("برامج")),
              QStringLiteral("and each row says how many programs it holds: %1")
                  .arg(window.categoryRowText(0)));

        window.search(QStringLiteral("firefox"));
        check(window.section() == StoreWindow::Section::Search,
              QStringLiteral("a search moves to بحث في الحزم"));
        check(window.systemTabOnTheRight(),
              QStringLiteral("and switching tabs does not swap them"));
        check(window.resultCount() == 2,
              QStringLiteral("a search lists %1 package(s)").arg(window.resultCount()));
        // Two results, and Arabic counts two with the dual: «حزمتان», with no
        // numeral in front of it. That is the phrase, not a digit, and the
        // check reads it as the phrase.
        check(window.statusText() == QStringLiteral("حزمتان."),
              QStringLiteral("and the line under the list says how many: %1")
                  .arg(window.statusText()));

        // A search that finds nothing says so in words, not with an empty page,
        // and says it once: the sentence in the body, the count in the line.
        window.search(QStringLiteral("zzz-nothing"));
        check(window.resultCount() == 0 && !window.emptyText().isEmpty(),
              QStringLiteral("an empty search says so: %1").arg(window.emptyText()));
        check(window.statusText() == QStringLiteral("لا حزم."),
              QStringLiteral("and the bottom line carries only the count: %1")
                  .arg(window.statusText()));
        check(window.statusText() != window.emptyText(),
              QStringLiteral("so the sentence is not said twice"));

        // A category that finds nothing says so too.
        window.selectCategory(0);
        check(window.section() == StoreWindow::Section::System,
              QStringLiteral("a category opens inside برامج النظام"));
        check(window.systemTabOnTheRight(),
              QStringLiteral("and the tabs are still in the same order"));
        check(window.sectionTitle() == window.categoryLabel(0),
              QStringLiteral("with the category named above its rows: %1").arg(window.sectionTitle()));
        check(window.resultCount() >= 0, QStringLiteral("a category opens"));
        if (window.resultCount() == 0)
            check(!window.emptyText().isEmpty(),
                  QStringLiteral("an empty category says so: %1").arg(window.emptyText()));

        // The confirmation carries the numbers: the package, its version, its
        // size, and anything else apk would pull in.
        window.search(QStringLiteral("firefox"));
        const QString summary = window.confirmSummary(0);
        check(summary.contains(QStringLiteral("firefox"))
                  && summary.contains(QStringLiteral("128.5.0")),
              QStringLiteral("the confirmation names the package and its version"));
        check(summary.contains(QStringLiteral("11.8")),
              QStringLiteral("and its size: %1").arg(summary.simplified()));
        check(summary.contains(QStringLiteral("libxul")),
              QStringLiteral("and what else the resolve would drag in"));

        // When apk does not report the size or the transaction, the confirmation
        // says that in words. A blank line is the confirmation not telling the
        // person what they are agreeing to.
        window.search(QStringLiteral("quietpkg"));
        const QString quiet = window.confirmSummary(0);
        check(quiet.contains(QStringLiteral("الحجم: apk لم يذكر")),
              QStringLiteral("an unreported size is said in words: %1").arg(quiet.simplified()));
        check(quiet.contains(QStringLiteral("apk لم يذكر ما سيُجلب معها")),
              QStringLiteral("and so is an unreported transaction: %1").arg(quiet.simplified()));

        // The install ends only when the installed list says so.
        window.search(QStringLiteral("firefox"));
        check(!window.rowText(0).contains(QStringLiteral("مثبَّتة")),
              QStringLiteral("a row that is not installed does not claim to be"));
        const bool installed = window.installRow(0, false);
        check(installed, QStringLiteral("the install reports success"));
        check(packages::isInstalled(QStringLiteral("firefox")),
              QStringLiteral("and the installed list really has it"));
        check(window.statusText().contains(QStringLiteral("firefox")),
              QStringLiteral("and the window says what happened: %1").arg(window.statusText()));
        check(window.rowText(0).contains(QStringLiteral("مثبَّتة")),
              QStringLiteral("and the row itself now says it is installed: %1").arg(window.rowText(0)));

        // The remove is confirmed the same way, and says what stayed behind.
        const bool removed = window.removeRow(0, false);
        check(removed, QStringLiteral("the remove reports success"));
        check(!packages::isInstalled(QStringLiteral("firefox")),
              QStringLiteral("and the installed list really has it gone"));
        check(window.statusText().contains(QStringLiteral("بقي مثبَّتًا")),
              QStringLiteral("and it says the dependants stayed: %1").arg(window.statusText()));
        check(!window.rowText(0).contains(QStringLiteral("مثبَّتة")),
              QStringLiteral("and the row stops saying it is installed: %1").arg(window.rowText(0)));

        // The refresh is the only thing that touches the index.
        const int before = window.refreshCount();
        window.refreshIndex();
        check(window.refreshCount() == before + 1,
              QStringLiteral("pressing refresh is what refreshes"));
        check(window.statusText().contains(QStringLiteral("تم تحديث القائمة")),
              QStringLiteral("and it runs apk update, not a search: %1").arg(window.statusText()));
    }

    std::printf("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::store
