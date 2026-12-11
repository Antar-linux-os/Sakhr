#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// The store's categories: one list, one place, so renaming any of them is one
// line and nothing else in the window has to know.
//
// THIS IS A PROPOSAL, NOT HIS WORDS. The one name that is his is «أدوات النظام»:
// he used it himself when he told someone where GParted lives. The rest are
// derived from the apps he says the distro ships with (Firefox, MPV, Audacious,
// Mousepad, an image viewer, an archive tool, the screenshot tool), on the rule
// that the store's job is the things a person actually installs on this machine.
// He sees the frames and renames what he wants; until then these are ours.
//
// The packages are the Alpine 3.25 names the category would search for. They are
// candidates until the index is reachable from a real machine, and the store
// shows what apk actually returns, so a wrong name here shows up as an empty
// category that says so in words, never as a broken row.
namespace sakhr::store {

struct Category
{
    QString label;
    QStringList packages;
};

const QVector<Category> &categories();

} // namespace sakhr::store
