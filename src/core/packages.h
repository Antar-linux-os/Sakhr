#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

// apk, as the shell talks to it.
//
// المتجر is a thin window over the package manager the distro already has, not
// a catalogue of its own: the list comes from apk, the install is apk's, and the
// progress is apk's own output. When apk is missing, or the repository is
// unreachable, the store says that in apk's words instead of showing an empty
// list and calling it a day.
//
// Changing the system needs root. The elevator is named, never assumed: pkexec
// first (the prompt then says which program is asking and why), then doas, then
// sudo. When none of them is there, the window says who has to install it rather
// than opening a prompt that cannot work.
namespace sakhr::packages {

struct Package
{
    QString name;
    QString version;    // apk's version, without the release
    QString release;    // "r0"; apk always prints it, and it is part of what a person sees
    QString description;
    bool installed = false;

    // The version as apk writes it: 1.8.9-r0.
    QString fullVersion() const
    {
        return release.isEmpty() ? version : version + QLatin1Char('-') + release;
    }
};

QString tool();          // apk, or empty when the machine has none
bool available();

// The parsers are separate so the check can feed them apk's own text.
QVector<Package> parseSearch(const QString &text);      // `apk search -v`
QVector<Package> parseInstalled(const QString &text);   // `apk info -v`
QString parseDescription(const QString &text);          // `apk info -a`

// Asks apk. Empty, with `error` in apk's own words, when it cannot answer.
QVector<Package> search(const QString &term, QString *error = nullptr);
QVector<Package> installed(QString *error = nullptr);

// What apk would do if asked, before anything changes: the packages the
// transaction would add, from `apk add --simulate`. The first entry is the one
// the person asked for; anything after it is what the resolve dragged in, and
// the window shows that list separately rather than letting a browser install
// turn into a system upgrade.
struct Plan
{
    QStringList packages;
    // Whether apk actually said what the transaction would do. An empty list
    // from a simulate that printed nothing is not "nothing else"; it is "apk did
    // not say", and the confirmation has to tell those two apart.
    bool reported = false;
    bool touchesMore() const { return packages.size() > 1; }
};

Plan plan(const QString &name, QString *error = nullptr);

// Is this package in apk's installed list right now? The window asks after a
// change instead of trusting an exit code.
bool isInstalled(const QString &name, QString *error = nullptr);

// What apk says the package weighs, in bytes, or -1 when apk does not say. The
// window prints the number when there is one and says apk does not report it
// when there is not, rather than making one up.
qint64 installedSize(const QString &name, QString *error = nullptr);
QString humanSize(qint64 bytes);

// The program that will ask for the password, empty when there is none.
QString elevator();
// The whole command, for the confirmation the person reads before anything
// changes: "pkexec apk add firefox".
QString commandLine(const QString &action, const QString &name);

// Are we already root? Then apk needs no elevator: the process can change the
// system itself, and asking for a password that is not needed is a lie about
// what is going on.
bool elevated();

// `apk update`, the one command that talks to the repository. The refresh
// button runs this; a search reads the index it leaves behind.
bool update(QString *error = nullptr,
            const std::function<void(const QString &line)> &progress = {});

// Runs the change and hands every line apk prints to `progress`, so the window
// can show real progress instead of a spinner. False, with `error` filled, when
// the elevator refuses, the network is gone or apk fails; a refusal is never
// swallowed.
bool run(const QString &action, const QString &name, QString *error = nullptr,
         const std::function<void(const QString &line)> &progress = {});

inline bool install(const QString &name, QString *error = nullptr,
                    const std::function<void(const QString &line)> &progress = {})
{
    return run(QStringLiteral("add"), name, error, progress);
}

inline bool remove(const QString &name, QString *error = nullptr,
                   const std::function<void(const QString &line)> &progress = {})
{
    return run(QStringLiteral("del"), name, error, progress);
}

} // namespace sakhr::packages
