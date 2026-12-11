#include "core/packages.h"

#include <QProcess>
#include <QStandardPaths>

#include <unistd.h>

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
            *error = QStringLiteral("مش قادر أشغّل %1.").arg(program);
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

} // namespace

QString tool()
{
    return QStandardPaths::findExecutable(QStringLiteral("apk"));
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
        QString head = dash >= 0 ? line.left(dash) : line;
        package.description = dash >= 0 ? line.mid(dash + 3).trimmed() : QString();
        // The version is what follows the last '-' in the head, and the name is
        // what comes before it: apk's own -v format.
        const int split = head.lastIndexOf(QLatin1Char('-'));
        if (split > 0) {
            package.name = head.left(split);
            package.version = head.mid(split + 1);
        } else {
            package.name = head;
        }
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
        const int split = line.lastIndexOf(QLatin1Char('-'));
        if (split > 0) {
            package.name = line.left(split);
            package.version = line.mid(split + 1);
        } else {
            package.name = line;
        }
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
            *error = QStringLiteral("مفيش apk على الجهاز ده.");
        return {};
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("search"), QStringLiteral("-v"), term}, &out, &message)) {
        if (error)
            *error = message;
        return {};
    }
    return parseSearch(out);
}

QVector<Package> installed(QString *error)
{
    if (!available()) {
        if (error)
            *error = QStringLiteral("مفيش apk على الجهاز ده.");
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
            *error = QStringLiteral("مفيش apk على الجهاز ده.");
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
    // Every non-empty line that is not a progress or summary line names a
    // package: apk prints them one per line, name-version.
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (line.startsWith(QLatin1Char('(')) || line.startsWith(QLatin1String("OK:"))
            || line.startsWith(QLatin1String("Need to ")) || line.contains(QLatin1Char(' ')))
            continue;   // a progress or summary line, not a package
        result.packages.append(line);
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
            *error = QStringLiteral("مفيش apk على الجهاز ده.");
        return -1;
    }
    QString out;
    QString message;
    if (!runTool(tool(), {QStringLiteral("info"), QStringLiteral("-s"), name}, &out, &message)) {
        if (error)
            *error = message;
        return -1;
    }
    // apk info -s prints "<bytes> <package>". Take the first number on the line.
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList fields = line.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts);
        for (const QString &field : fields) {
            bool ok = false;
            const qint64 value = field.toLongLong(&ok);
            if (ok && value > 0)
                return value;
        }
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
                                       : (ask.isEmpty() ? QStringLiteral("(مفيش)") : ask);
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
            *error = QStringLiteral("مش قادر أشغّل %1.").arg(program);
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
            *error = QStringLiteral("محتاج صلاحية المدير، ومفيش pkexec ولا doas ولا sudo "
                                    "على الجهاز. ركّب الحزمة من سطر الأوامر كـ root.");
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
            *error = QStringLiteral("مفيش apk على الجهاز ده، فمفيش قايمة تتحدّث.");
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
            *error = QStringLiteral("مفيش apk على الجهاز ده، فمفيش حاجة تتثبت.");
        return false;
    }
    QString program;
    QStringList arguments;
    if (!privileged({action, name}, &program, &arguments, error))
        return false;
    return stream(program, arguments, error, progress);
}

} // namespace sakhr::packages
