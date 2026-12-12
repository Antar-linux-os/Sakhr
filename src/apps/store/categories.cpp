#include "categories.h"

namespace sakhr::store {

const QVector<Category> &categories()
{
    static const QVector<Category> list = {
        {QStringLiteral("الإنترنت"),
         {QStringLiteral("firefox"), QStringLiteral("thunderbird"), QStringLiteral("telegram-desktop")}},
        // Two players, not three: vlc came off the list because the live session
        // runs as root and vlc refuses to start as root, so listing it would be
        // an entry that installs and then does nothing when it is opened.
        {QStringLiteral("الوسائط"),
         {QStringLiteral("mpv"), QStringLiteral("audacious")}},
        {QStringLiteral("الكتابة والمكتب"),
         {QStringLiteral("mousepad"), QStringLiteral("libreoffice"), QStringLiteral("abiword"),
          QStringLiteral("evince")}},
        // The viewer this machine already ships is lximage-qt, so that is the one
        // the store names. feh went: its desktop entry opens a named file and is
        // not something a person launches from a menu.
        {QStringLiteral("الصور"),
         {QStringLiteral("lximage-qt"), QStringLiteral("imagemagick")}},
        // lxqt-archiver is the archive tool on the image; file-roller is the
        // alternative for archives lxqt-archiver does not handle. 7zip is the
        // name Alpine has: p7zip was removed before 3.25 and an entry for it
        // could never install anything.
        {QStringLiteral("الملفات والضغط"),
         {QStringLiteral("lxqt-archiver"), QStringLiteral("file-roller"), QStringLiteral("7zip")}},
        // His own words, and the one name in this list that is not ours.
        {QStringLiteral("أدوات النظام"),
         {QStringLiteral("gparted"), QStringLiteral("htop"), QStringLiteral("fastfetch"),
          QStringLiteral("kcalc"), QStringLiteral("qterminal")}},
    };
    return list;
}

} // namespace sakhr::store
