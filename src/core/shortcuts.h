#pragma once

#include <QString>
#include <QVector>

namespace sakhr {

// One row of docs/shortcuts.md. The table lives in code because the probe and
// the shell have to agree on it: the probe reads it with --shortcuts-dump and
// fails on any row whose action cannot run, and the shell uses the same rows to
// install its grabs.
struct Shortcut
{
    QString id;          // stable name, the probe prints it
    QString keys;        // how it is written in the table
    QString action;      // what the shell does when it fires
    QString owner;       // "shell" or "compositor"
    QString state;       // "bound", "stub" (target not built yet), "none" (no equivalent)
};

class Shortcuts
{
public:
    // The full table, in the order docs/shortcuts.md lists it.
    static QVector<Shortcut> all();

    // Only the rows the shell itself owns and can run.
    static QVector<Shortcut> owned();

    // The command a row runs, for the rows whose action is a shell command.
    static QString commandFor(const QString &id);
};

} // namespace sakhr
