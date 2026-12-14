#include "core/packages.h"

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

#include <unistd.h>

#include <algorithm>

namespace sakhr::packages {
namespace {

// One tool call, no shell, so nothing typed into the search box is ever
// interpreted by anything.
bool runTool(const QString &program, const QStringList &arguments, QString *out, QString *error)
{
    QProcess process;
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        if (error)
            *error = QStringLiteral("تعذّر تشغيل %1: البرنامج غير موجود أو لا يمكن تنفيذه.").arg(program);
        return false;
    }
    process.waitForFinished(60000);
    const QString stdoutText = QString::fromUtf8(process.readAllStandardOutput());
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (out)
        *out = stdoutText;
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) {
            *error = stderrText.isEmpty()
                         ? QStringLiteral("%1 رفض (%2).").arg(program).arg(process.exitCode())
                         : stderrText;
        }
        return false;
    }
    return true;
}

// apk's name-version-release, split the way apk splits it: the version starts
// at the last '-' that is followed by a digit, so "pv-1.8.9-r0" is pv / 1.8.9 /
// r0 and "firefox-esr-115.11.0" is firefox-esr / 115.11.0. Then the trailing
// "-rN" is the release, which apk always prints and never omits.
void splitNameVersion(const QString &head, Package *package)
{
    QString name = head;
    QString version;
    for (int i = head.size() - 1; i > 0; --i) {
        if (head.at(i) != QLatin1Char('-'))
            continue;
        if (i + 1 >= head.size() || !head.at(i + 1).isDigit())
            continue;
        name = head.left(i);
        version = head.mid(i + 1);
        break;
    }
    const int release = version.lastIndexOf(QLatin1String("-r"));
    if (release > 0 && version.mid(release + 2).toInt() >= 0
        && !version.mid(release + 2).isEmpty()
        && version.mid(release + 2).at(0).isDigit()) {
        package->version = version.left(release);
        package->release = version.mid(release + 1);
    } else {
        package->version = version;
        package->release.clear();
    }
    package->name = name;
}

} // namespace

QString tool()
{
    // PATH first, then the places apk actually lives. apk is /sbin/apk on
    // Alpine, and a graphical session does not inherit a login shell's PATH, so
    // a store that looked only at PATH could say "no apk" on a machine that has
    // one and then be decoration for the whole desktop.
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("apk"));
    if (!fromPath.isEmpty())
        return fromPath;
    for (const QString &dir : {QStringLiteral("/sbin"), QStringLiteral("/usr/sbin"),
                               QStringLiteral("/bin"), QStringLiteral("/usr/bin")}) {
        const QString candidate = dir + QStringLiteral("/apk");
        if (QFileInfo(candidate).isExecutable())
            return candidate;
    }
    return QString();
}

bool available()
{
    return !tool().isEmpty();
}

QVector<Package> parseSearch(const QString &text)
{
    // apk search -v prints one package per line: name-version - description.
    QVector<Package> found;
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        Package package;
        const int dash = line.indexOf(QStringLiteral(" - "));
        const QString head = dash >= 0 ? line.left(dash) : line;
        package.description = dash >= 0 ? line.mid(dash + 3).trimmed() : QString();
        // apk search -v prints "name-version-release - description".
        splitNameVersion(head.trimmed(), &package);
        if (!package.name.isEmpty())
            found.append(package);
    }
    return found;
}

QVector<Package> parseInstalled(const QString &text)
{
    // apk info -v prints "name-version" one per line.
    QVector<Package> found;
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        Package package;
        // apk info -v prints "name-version-release", one per line.
        splitNameVersion(line, &package);
        package.installed = true;
        found.append(package);
    }
    return found;
}

QString parseDescription(const QString &text)
{
    // apk info -a puts the description after a "description:" line.
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (int i = 0; i < lines.size(); ++i) {
        if (lines.at(i).trimmed() == QLatin1String("description:")) {
            if (i + 1 < lines.size())
                return lines.at(i + 1).trimmed();
        }
    }
    return QString();
}

QVector<Package> search(const QString &term, QString *error)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز.");
        return {};
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("search"), QStringLiteral("-v"), term}, &out, &message)) {
        if (error)
            *error = message;
        return {};
    }
    QVector<Package> found = parseSearch(out);
    // apk search is a substring search, so "pv" comes back with forty-four
    // packages and the one asked for buried in them. The order is the answer:
    // the exact name, then the ones that start with it, then the rest.
    std::stable_sort(found.begin(), found.end(), [&term](const Package &a, const Package &b) {
        const auto rank = [&term](const Package &package) {
            if (package.name.compare(term, Qt::CaseInsensitive) == 0)
                return 0;
            if (package.name.startsWith(term, Qt::CaseInsensitive))
                return 1;
            return 2;
        };
        return rank(a) < rank(b);
    });
    return found;
}

QVector<Package> installed(QString *error)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز.");
        return {};
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("info"), QStringLiteral("-v")}, &out, &message)) {
        if (error)
            *error = message;
        return {};
    }
    return parseInstalled(out);
}

Plan plan(const QString &name, QString *error)
{
    Plan result;
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز.");
        return result;
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("add"), QStringLiteral("--simulate"), name}, &out,
                 &message)) {
        if (error)
            *error = message;
        return result;
    }
    // apk add --simulate prints the transaction it would run:
    //   (1/2) Installing pv (1.8.9-r0)
    //   (2/2) Upgrading musl (1.2.5-r0 -> 1.2.5-r1)
    //   OK: 1056 MiB in 366 packages
    // The names after "Installing" and "Upgrading" are the transaction. The
    // "OK:" line is apk saying it finished the resolve, which is what makes an
    // empty list a real "nothing else" rather than a silent blank.
    static const QRegularExpression step(
        QStringLiteral(R"(\(\d+/\d+\)\s+(?:Installing|Upgrading|Downgrading|Reinstalling)\s+(\S+))"));
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.startsWith(QLatin1String("OK:")))
            result.reported = true;
        const auto match = step.match(line);
        if (match.hasMatch()) {
            result.reported = true;
            result.packages.append(match.captured(1));
        }
    }
    return result;
}

bool isInstalled(const QString &name, QString *error)
{
    QString message;
    const QVector<Package> list = installed(&message);
    if (!message.isEmpty() && list.isEmpty()) {
        if (error)
            *error = message;
        return false;
    }
    for (const Package &package : list) {
        if (package.name == name)
            return true;
    }
    return false;
}

qint64 installedSize(const QString &name, QString *error)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز.");
        return -1;
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("info"), QStringLiteral("-s"), name}, &out, &message)) {
        if (error)
            *error = message;
        return -1;
    }
    // apk info -s prints a header and then the number on the next line:
    //   pv-1.8.9-r0 installed size:
    //   72 KiB
    // A number without its unit is not a size, so the unit is required; when it
    // is missing we say apk did not report one instead of inventing bytes.
    static const QRegularExpression sizeLine(
        QStringLiteral(R"(^\s*([0-9]+(?:\.[0-9]+)?)\s*([KMG]i?B)\s*$)"));
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const auto match = sizeLine.match(raw);
        if (!match.hasMatch())
            continue;
        const double value = match.captured(1).toDouble();
        const QString unit = match.captured(2).toUpper();
        qint64 factor = 1024;
        if (unit.startsWith(QLatin1Char('M')))
            factor = 1024 * 1024;
        else if (unit.startsWith(QLatin1Char('G')))
            factor = 1024LL * 1024 * 1024;
        return qRound64(value * factor);
    }
    return -1;
}

QString humanSize(qint64 bytes)
{
    if (bytes < 0)
        return QString();
    if (bytes < 1024)
        return QStringLiteral("%1 بايت").arg(bytes);
    if (bytes < 1024 * 1024)
        return QStringLiteral("%1 ك.ب").arg(qRound(bytes / 1024.0));
    return QStringLiteral("%1 م.ب").arg(QString::number(bytes / (1024.0 * 1024.0), 'f', 1));
}

QString elevator()
{
    for (const char *program : {"pkexec", "doas", "sudo"}) {
        const QString found = QStandardPaths::findExecutable(QString::fromLatin1(program));
        if (!found.isEmpty())
            return found;
    }
    return QString();
}

bool elevated()
{
    return ::geteuid() == 0;
}

QString commandLine(const QString &action, const QString &name)
{
    const QString ask = elevated() ? QString() : elevator();
    const QString toolPath = tool();
    const QString program = elevated() ? QStringLiteral("(root)")
                                       : (ask.isEmpty() ? QStringLiteral("(لا يوجد)") : ask);
    return QStringLiteral("%1 %2 %3 %4")
        .arg(program, toolPath.isEmpty() ? QStringLiteral("apk") : toolPath, action, name);
}

namespace {

// Starts a program, hands every line it prints to `progress` as it arrives, and
// keeps the whole output for the error when it fails.
bool stream(const QString &program, const QStringList &arguments, QString *error,
            const std::function<void(const QString &line)> &progress)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    process.start(program, arguments);
    if (!process.waitForStarted(5000)) {
        if (error)
            *error = QStringLiteral("تعذّر تشغيل %1: البرنامج غير موجود أو لا يمكن تنفيذه.").arg(program);
        return false;
    }
    QString collected;
    QObject::connect(&process, &QProcess::readyRead, &process, [&process, &collected, &progress]() {
        const QString chunk = QString::fromUtf8(process.readAll());
        collected += chunk;
        if (progress) {
            const QStringList lines = chunk.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
            for (const QString &line : lines)
                progress(line.trimmed());
        }
    });
    process.waitForFinished(-1);
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) {
            const QString trimmed = collected.trimmed();
            *error = trimmed.isEmpty()
                         ? QStringLiteral("%1 رفض (%2).").arg(program).arg(process.exitCode())
                         : trimmed;
        }
        return false;
    }
    return true;
}

// The program and its arguments for a privileged apk call: apk itself when we
// are root, the elevator in front of it when we are not.
bool privileged(const QStringList &arguments, QString *program, QStringList *full, QString *error)
{
    if (elevated()) {
        *program = tool();
        *full = arguments;
        return true;
    }
    const QString ask = elevator();
    if (ask.isEmpty()) {
        if (error) {
            *error = QStringLiteral("يتطلب صلاحية المدير، ولا يوجد pkexec ولا doas ولا sudo "
                                    "على الجهاز. ثبّت الحزمة من سطر الأوامر بصلاحية root.");
        }
        return false;
    }
    *program = ask;
    full->clear();
    full->append(tool());
    full->append(arguments);
    return true;
}

} // namespace

bool update(QString *error, const std::function<void(const QString &line)> &progress)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز، فلا توجد قائمة تُحدَّث.");
        return false;
    }
    QString program;
    QStringList arguments;
    if (!privileged({QStringLiteral("update")}, &program, &arguments, error))
        return false;
    return stream(program, arguments, error, progress);
}

bool run(const QString &action, const QString &name, QString *error,
         const std::function<void(const QString &line)> &progress)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("لا يوجد apk على هذا الجهاز، فلا يوجد ما يمكن تثبيته.");
        return false;
    }
    QString program;
    QStringList arguments;
    if (!privileged({action, name}, &program, &arguments, error))
        return false;
    return stream(program, arguments, error, progress);
}

} // namespace sakhr::packages
