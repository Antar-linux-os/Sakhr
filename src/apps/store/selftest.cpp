#include "selftest.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QProcess>

#include <cstdio>

#include "categories.h"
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
    write(state, "musl-1.2.5\nbusybox-1.37.0\n");
    const QString apk = bin + QStringLiteral("/apk");
    write(apk, R"SH(#!/bin/sh
state="$(dirname "$0")/../installed.txt"
echo "$@" >> "$(dirname "$0")/../calls.log"
case "$1" in
  search)
    case "$3" in
      firefox) printf 'firefox-128.5.0 - Fast, private browser\nfirefox-esr-115.0 - Extended support\n' ;;
      nothing) printf '' ;;
      *) printf 'error: no such package\n' >&2; exit 1 ;;
    esac
    ;;
  info)
    if [ "$2" = "-v" ]; then cat "$state"; exit 0; fi
    if [ "$2" = "-s" ]; then echo "12345678 $3"; exit 0; fi
    ;;
  add)
    if [ "$2" = "--simulate" ]; then
      printf '%s-128.5.0\n' "$3"
      printf 'libxul-128.5.0\n'
      exit 0
    fi
    if [ "$2" = "badpkg" ]; then
      echo "ERROR: unable to select packages:" >&2
      echo "  badpkg (no such package)" >&2
      exit 1
    fi
    echo "fetching packages..."
    echo "(1/2) Installing $2"
    echo "$2-128.5.0" >> "$state"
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

    // ---- apk's own text, in -------------------------------------------------
    const QVector<packages::Package> found = packages::search(QStringLiteral("firefox"));
    check(found.size() == 2, QStringLiteral("apk search gives %1 package(s)").arg(found.size()));
    if (found.size() == 2) {
        check(found.at(0).name == QStringLiteral("firefox")
                  && found.at(0).version == QStringLiteral("128.5.0"),
              QStringLiteral("a result reads as %1 %2")
                  .arg(found.at(0).name, found.at(0).version));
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
    check(plan.packages.contains(QStringLiteral("libxul-128.5.0")),
          QStringLiteral("the plan names what else would come in"));

    // ---- the size, or an honest nothing ------------------------------------
    const qint64 size = packages::installedSize(QStringLiteral("firefox"));
    check(size == 12345678, QStringLiteral("apk's size reads as %1 bytes").arg(size));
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

    std::printf("\n%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}

} // namespace sakhr::store
