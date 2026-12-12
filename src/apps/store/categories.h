#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// The store's categories: one list, one place, so renaming any of them is one
// line and nothing else in the window has to know.
//
// The category names are ours except one: «أدوات النظام» is his, letter for
// letter, from where he told someone GParted lives.
//
// The eighteen entries were audited on 12 December 2026 against Alpine 3.25 and
// against the package lists this image is built from: each one was installed on
// a clean Alpine root and launched, and the launch had to produce a window. What
// that audit changed, and why, is in the comments beside the entries in
// categories.cpp. Two rules came out of it and hold for anything added here:
// every name must exist in the Alpine release the image uses (p7zip does not;
// 7zip is its name now), and an entry that installs but cannot open on this
// machine does not belong on the list (vlc, under a live session that runs as
// root).
//
// The store shows what apk actually returns, so a wrong name here shows up as an
// empty category that says so in words, never as a broken row.
namespace sakhr::store {

struct Category
{
    QString label;
    QStringList packages;
};

const QVector<Category> &categories();

} // namespace sakhr::store
