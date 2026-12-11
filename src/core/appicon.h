#pragma once

#include <QString>

namespace sakhr {

// The mark a program's own .desktop entry names, and the file that name
// resolves to through the icon theme. An empty `name` means the program has no
// entry, or its entry has no Icon=: the caller draws the neutral mark then,
// because guessing a file name is how a button ends up with someone else's
// picture on it.
struct AppIcon
{
    QString name; // the Icon= value, as the entry wrote it
    QString file; // the file the theme resolved it to, empty when nothing did

    bool hasName() const { return !name.isEmpty(); }
};

// Looks the command up among this machine's .desktop entries and resolves the
// icon it names. The icon theme's own order decides: the scalable file first
// where the theme has one, so a 22 pixel button stays sharp, then the sized
// directories, then the old /usr/share/pixmaps.
AppIcon iconForCommand(const QString &command);

} // namespace sakhr
