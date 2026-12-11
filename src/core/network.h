#pragma once

#include <QString>
#include <QVector>

// The machine's own network facts, read where the kernel and the distro keep
// them, with the distro's own manager as the adapter PLAN.md asks for.
//
// Interfaces come from /sys/class/net and getifaddrs: every Linux has them and
// they need no daemon, so the wired half of the page works on a bare install.
// Wi-Fi comes from the manager the distro ships, nmcli (NetworkManager) today;
// connman and iwd are named here because the page has to tell the person which
// one it found, but they are not wired yet and the page says so instead of
// showing an empty list. Airplane mode is rfkill's soft block, which needs no
// daemon at all.
namespace sakhr::network {

enum class Backend { None, NetworkManager, Connman, Iwctl };

Backend backend();
QString backendTool();   // nmcli, connmanctl, iwctl, or empty

struct WifiNetwork
{
    QString ssid;
    int signal = 0;   // 0..100
    bool secure = false;
    bool connected = false;
};

// nmcli's terse output, where ':' and '\' inside a field arrive escaped.
QVector<WifiNetwork> parseNmcliWifi(const QString &text);

// Asks the manager for the visible networks. Empty, with `error` filled, when
// there is no manager here or it refuses.
QVector<WifiNetwork> wifiNetworks(QString *error = nullptr);

// Joins one. The passphrase goes in on stdin, never in argv, where every other
// process on the machine could read it. A refusal comes back in `error`, in the
// manager's own words, so the page can show it rather than swallow it.
bool connectWifi(const WifiNetwork &network, const QString &passphrase, QString *error = nullptr);

struct Interface
{
    QString name;
    bool wireless = false;
    bool up = false;
    bool carrier = false;
    QString address;   // first IPv4, empty when there is none

    QString state() const;   // متوصل / مفصول / مقفول
};

// The root can be pointed somewhere else, which is how the self-test runs
// against a made-up tree instead of the build machine's hardware.
QString netRoot();
QVector<Interface> interfaces(const QString &root = QString());

// ---- airplane mode ----------------------------------------------------------

struct Radio
{
    int index = 0;    // rfkillN
    QString type;     // wlan, bluetooth, wwan, ...
    bool soft = false;
    bool hard = false;
};

QString rfkillRoot();     // SAKHR_RFKILL_ROOT, else /sys/class/rfkill
QString rfkillDevice();   // SAKHR_RFKILL_DEVICE, else /dev/rfkill
QVector<Radio> radios(const QString &root = QString());

// True when there is a radio and every one of them is soft-blocked.
bool airplaneMode();

// Writes one change per radio to the rfkill device. False, with `error`, when
// the device is missing or refuses; a machine with no radio says so.
bool setAirplaneMode(bool on, QString *error = nullptr);

} // namespace sakhr::network
