#include "core/network.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>

#include <arpa/inet.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstdint>

namespace sakhr::network {
namespace {

QString readText(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(file.readAll()).trimmed();
}

// One tool call, no shell, so nothing in a name is ever interpreted.
bool runTool(const QString &tool, const QStringList &arguments, const QByteArray &input,
             QString *out, QString *error)
{
    QProcess process;
    process.start(tool, arguments);
    if (!process.waitForStarted(5000)) {
        if (error)
            *error = QStringLiteral("تعذّر تشغيل %1: البرنامج غير موجود أو لا يمكن تنفيذه.").arg(tool);
        return false;
    }
    if (!input.isEmpty())
        process.write(input);
    process.closeWriteChannel();
    process.waitForFinished(20000);
    const QString stdoutText = QString::fromUtf8(process.readAllStandardOutput());
    const QString stderrText = QString::fromUtf8(process.readAllStandardError()).trimmed();
    if (out)
        *out = stdoutText;
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        if (error) {
            *error = stderrText.isEmpty()
                         ? QStringLiteral("%1 رفض (%2)").arg(tool).arg(process.exitCode())
                         : stderrText;
        }
        return false;
    }
    return true;
}

// nmcli -t escapes a ':' and a '\' inside a field with a backslash.
QStringList splitTerse(const QString &line)
{
    QStringList fields;
    QString current;
    bool escaped = false;
    for (const QChar character : line) {
        if (escaped) {
            current.append(character);
            escaped = false;
        } else if (character == QLatin1Char('\\')) {
            escaped = true;
        } else if (character == QLatin1Char(':')) {
            fields.append(current);
            current.clear();
        } else {
            current.append(character);
        }
    }
    fields.append(current);
    return fields;
}

QHash<QString, QString> ipv4ByInterface()
{
    QHash<QString, QString> addresses;
    struct ifaddrs *list = nullptr;
    if (getifaddrs(&list) != 0)
        return addresses;
    for (struct ifaddrs *entry = list; entry; entry = entry->ifa_next) {
        if (!entry->ifa_addr || entry->ifa_addr->sa_family != AF_INET)
            continue;
        const QString name = QString::fromUtf8(entry->ifa_name);
        if (addresses.contains(name))
            continue;
        char buffer[INET_ADDRSTRLEN] = {0};
        const auto *address = reinterpret_cast<const struct sockaddr_in *>(entry->ifa_addr);
        if (inet_ntop(AF_INET, &address->sin_addr, buffer, sizeof(buffer)))
            addresses.insert(name, QString::fromUtf8(buffer));
    }
    freeifaddrs(list);
    return addresses;
}

// rfkill's own numbering, from its uapi header. The sysfs names are what the
// kernel calls the same thing in /sys/class/rfkill/<name>/type.
std::uint8_t rfkillType(const QString &name)
{
    if (name == QLatin1String("wlan"))
        return 1;
    if (name == QLatin1String("bluetooth"))
        return 2;
    if (name == QLatin1String("uwb"))
        return 3;
    if (name == QLatin1String("wimax"))
        return 4;
    if (name == QLatin1String("wwan"))
        return 5;
    if (name == QLatin1String("gps"))
        return 6;
    if (name == QLatin1String("fm"))
        return 7;
    if (name == QLatin1String("nfc"))
        return 8;
    return 0;
}

} // namespace

// ---- the manager ------------------------------------------------------------

QString backendTool()
{
    for (const char *tool : {"nmcli", "connmanctl", "iwctl"}) {
        const QString found = QStandardPaths::findExecutable(QString::fromLatin1(tool));
        if (!found.isEmpty())
            return QString::fromLatin1(tool);
    }
    return QString();
}

Backend backend()
{
    const QString tool = backendTool();
    if (tool == QLatin1String("nmcli"))
        return Backend::NetworkManager;
    if (tool == QLatin1String("connmanctl"))
        return Backend::Connman;
    if (tool == QLatin1String("iwctl"))
        return Backend::Iwctl;
    return Backend::None;
}

QVector<WifiNetwork> parseNmcliWifi(const QString &text)
{
    QVector<WifiNetwork> networks;
    const QStringList lines = text.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        const QStringList fields = splitTerse(line);
        if (fields.size() < 4)
            continue;
        WifiNetwork network;
        network.connected = fields.at(0).trimmed() == QLatin1String("*");
        network.ssid = fields.at(1);
        if (network.ssid.isEmpty())
            continue;   // a hidden network has no name to show
        network.signal = fields.at(2).toInt();
        const QString security = fields.at(3).trimmed();
        network.secure = !security.isEmpty() && security != QLatin1String("--")
                         && security != QLatin1String("open");
        bool seen = false;
        for (const WifiNetwork &existing : networks) {
            if (existing.ssid == network.ssid) {
                seen = true;
                break;
            }
        }
        if (!seen)
            networks.append(network);
    }
    return networks;
}

QVector<WifiNetwork> wifiNetworks(QString *error)
{
    const QString tool = backendTool();
    if (tool.isEmpty()) {
        if (error)
            *error = QStringLiteral("لا يوجد مدير شبكة على هذا الجهاز (nmcli، connmanctl، iwctl).");
        return {};
    }
    if (tool != QLatin1String("nmcli")) {
        if (error)
            *error = QStringLiteral("الموصّل المتوفر لديك %1، ولم يُوصل بالصفحة بعد.").arg(tool);
        return {};
    }
    QString out;
    QString message;
    if (!runTool(tool,
                 {QStringLiteral("-t"), QStringLiteral("-f"),
                  QStringLiteral("IN-USE,SSID,SIGNAL,SECURITY"),
                  QStringLiteral("device"), QStringLiteral("wifi"), QStringLiteral("list"),
                  QStringLiteral("--rescan"), QStringLiteral("no")},
                 QByteArray(), &out, &message)) {
        if (error)
            *error = message;
        return {};
    }
    return parseNmcliWifi(out);
}

bool connectWifi(const WifiNetwork &network, const QString &passphrase, QString *error)
{
    const QString tool = backendTool();
    if (tool != QLatin1String("nmcli")) {
        if (error) {
            *error = tool.isEmpty()
                         ? QStringLiteral("لا يوجد مدير شبكة على هذا الجهاز.")
                         : QStringLiteral("الموصّل المتوفر لديك %1، ولم يُوصل بالصفحة بعد.").arg(tool);
        }
        return false;
    }
    // --ask makes nmcli read the passphrase from stdin; it never appears in
    // argv, which /proc would show to every user on the machine.
    const QByteArray input = network.secure ? (passphrase + QLatin1Char('\n')).toUtf8() : QByteArray();
    QString out;
    QString message;
    const bool ok = runTool(tool,
                            {QStringLiteral("--ask"), QStringLiteral("device"),
                             QStringLiteral("wifi"), QStringLiteral("connect"), network.ssid},
                            input, &out, &message);
    if (!ok && error)
        *error = message;
    return ok;
}

// ---- interfaces -------------------------------------------------------------

QString Interface::state() const
{
    if (!up)
        return QStringLiteral("مقفل");
    return carrier ? QStringLiteral("متصل") : QStringLiteral("مفصول");
}

QString netRoot()
{
    const QString fromEnvironment = qEnvironmentVariable("SAKHR_NET_ROOT");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    return QStringLiteral("/sys/class/net");
}

QVector<Interface> interfaces(const QString &root)
{
    const QString base = root.isEmpty() ? netRoot() : root;
    const QHash<QString, QString> addresses = ipv4ByInterface();
    QVector<Interface> found;
    const QDir dir(base);
    const QStringList names = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &name : names) {
        if (name == QLatin1String("lo"))
            continue;   // the loopback is not a cable anyone plugs in
        const QString path = base + QLatin1Char('/') + name;
        Interface interface;
        interface.name = name;
        interface.wireless = QFileInfo::exists(path + QStringLiteral("/wireless"))
                             || QFileInfo::exists(path + QStringLiteral("/phy80211"));
        const QString operstate = readText(path + QStringLiteral("/operstate"));
        interface.up = operstate == QLatin1String("up") || operstate == QLatin1String("unknown");
        interface.carrier = readText(path + QStringLiteral("/carrier")) == QLatin1String("1");
        interface.address = addresses.value(name);
        found.append(interface);
    }
    return found;
}

// ---- airplane mode ----------------------------------------------------------

QString rfkillRoot()
{
    const QString fromEnvironment = qEnvironmentVariable("SAKHR_RFKILL_ROOT");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    return QStringLiteral("/sys/class/rfkill");
}

QString rfkillDevice()
{
    const QString fromEnvironment = qEnvironmentVariable("SAKHR_RFKILL_DEVICE");
    if (!fromEnvironment.isEmpty())
        return fromEnvironment;
    return QStringLiteral("/dev/rfkill");
}

QVector<Radio> radios(const QString &root)
{
    const QString base = root.isEmpty() ? rfkillRoot() : root;
    QVector<Radio> found;
    const QDir dir(base);
    const QStringList names = dir.entryList({QStringLiteral("rfkill*")}, QDir::Dirs, QDir::Name);
    for (const QString &name : names) {
        const QString path = base + QLatin1Char('/') + name;
        Radio radio;
        bool ok = false;
        radio.index = name.mid(6).toInt(&ok);
        if (!ok)
            continue;
        radio.type = readText(path + QStringLiteral("/type"));
        radio.soft = readText(path + QStringLiteral("/soft")) == QLatin1String("1");
        radio.hard = readText(path + QStringLiteral("/hard")) == QLatin1String("1");
        found.append(radio);
    }
    return found;
}

bool airplaneMode()
{
    const QVector<Radio> all = radios();
    if (all.isEmpty())
        return false;
    for (const Radio &radio : all) {
        if (!radio.soft)
            return false;
    }
    return true;
}

bool setAirplaneMode(bool on, QString *error)
{
    const QVector<Radio> all = radios();
    if (all.isEmpty()) {
        if (error)
            *error = QStringLiteral("لا يوجد راديو على هذا الجهاز يمكن إقفاله (rfkill فارغ).");
        return false;
    }
    const QString device = rfkillDevice();
    const QByteArray path = QFile::encodeName(device);
    const int handle = ::open(path.constData(), O_WRONLY | O_CLOEXEC);
    if (handle < 0) {
        if (error)
            *error = QStringLiteral("تعذّر فتح %1.").arg(device);
        return false;
    }
    // struct rfkill_event: index, type, op, soft, hard. op 2 is CHANGE, and
    // hard 0xff means "leave the hardware switch alone".
    bool ok = true;
    for (const Radio &radio : all) {
        unsigned char event[8] = {0};
        const std::uint32_t index = static_cast<std::uint32_t>(radio.index);
        event[0] = static_cast<unsigned char>(index & 0xff);
        event[1] = static_cast<unsigned char>((index >> 8) & 0xff);
        event[2] = static_cast<unsigned char>((index >> 16) & 0xff);
        event[3] = static_cast<unsigned char>((index >> 24) & 0xff);
        event[4] = rfkillType(radio.type);
        event[5] = 2;   // RFKILL_OP_CHANGE
        event[6] = on ? 1 : 0;
        event[7] = 0xff;
        const ssize_t written = ::write(handle, event, sizeof(event));
        if (written != static_cast<ssize_t>(sizeof(event))) {
            ok = false;
            if (error)
                *error = QStringLiteral("%1 رفض الأمر.").arg(device);
            break;
        }
    }
    ::close(handle);
    return ok;
}

} // namespace sakhr::network
