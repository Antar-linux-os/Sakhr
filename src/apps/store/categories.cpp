#include "categories.h"

namespace sakhr::store {

const QVector<Category> &categories()
{
    static const QVector<Category> list = {
        {QStringLiteral("الإنترنت"),
         {QStringLiteral("firefox"), QStringLiteral("thunderbird"), QStringLiteral("telegram-desktop")}},
        {QStringLiteral("الوسائط"),
         {QStringLiteral("mpv"), QStringLiteral("audacious"), QStringLiteral("vlc")}},
        {QStringLiteral("الكتابة والمكتب"),
         {QStringLiteral("mousepad"), QStringLiteral("libreoffice"), QStringLiteral("abiword")}},
        {QStringLiteral("الصور"),
         {QStringLiteral("gpicview"), QStringLiteral("feh"), QStringLiteral("imagemagick")}},
        {QStringLiteral("الملفات والضغط"),
         {QStringLiteral("xarchiver"), QStringLiteral("p7zip"), QStringLiteral("file-roller")}},
        // His own words, and the one name in this list that is not ours.
        {QStringLiteral("أدوات النظام"),
         {QStringLiteral("gparted"), QStringLiteral("htop"), QStringLiteral("fastfetch")}},
    };
    return list;
}

} // namespace sakhr::store
