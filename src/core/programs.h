#pragma once

#include <QString>
#include <QVector>

// The programs a person can actually start: the desktop entries the distro
// installs, read the way every launcher reads them.
//
// The list is the machine's own, never a table we carry, so a program that is
// not installed is not offered and one that is installed is. Entries that ask
// not to be shown (NoDisplay=true) stay out.
namespace sakhr::programs {

struct Program
{
    QString name;     // Name=, what the person reads
    QString command;  // Exec= with the field codes stripped, what runs
};

// The directories searched, in order. The root can be pointed somewhere else,
// which is how the self-test runs against made-up entries.
QStringList searchPaths();
QVector<Program> installed(const QStringList &paths = QStringList());

// One .desktop file's text, parsed. Empty when the entry is hidden or has no
// command.
Program parseEntry(const QString &text);

// The first of these that is actually installed, empty when none is. Used for
// the first-run defaults, which are written into the store once rather than
// computed every time the panel paints.
QString firstInstalled(const QStringList &candidates);

// The program whose command starts with `command`, for showing the current
// choice; empty when nothing installed matches.
QString nameFor(const QString &command, const QVector<Program> &list);

} // namespace sakhr::programs
