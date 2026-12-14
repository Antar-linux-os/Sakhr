#pragma once

#include <QColor>
#include <QPixmap>
#include <QString>
#include <QVector>

namespace sakhr::assets {

// The one picture the shell ships: the emblem that is both the wallpaper and
// the start button. It is a file in data/, not a drawing in the code, so it can
// be replaced without touching a line of C++.
struct Image
{
    QPixmap pixmap;
    QColor background; // the picture's own corner colour, so the desktop can match it

    bool isNull() const { return pixmap.isNull(); }
};

// Loaded once and kept.
Image wallpaper();

// Where it was found, for the log line and for the report.
QString wallpaperPath();

// One picture the edition ships as a choice in the picker.
struct Wallpaper
{
    QString name;  // the file's name without its extension, for the tooltip
    QString path;  // where it is now, in the build tree or installed
};

// Every picture in data/wallpapers/, sorted by file name. The picker builds its
// row from this list, so a picture added or removed there appears or disappears
// with no code change and no table to keep in step. Empty when the directory is
// not installed, which is what a light build that carries no pictures looks
// like.
QVector<Wallpaper> shippedWallpapers();

// The interface's one logo, lifted to a flat tint at the size asked for: the
// artwork's own luminance is the alpha, so it drops onto the button with no
// black box. data/logo.png is the logo the owner sent; when that file is missing the
// same mark is taken from the wallpaper instead, so an old install still draws.
QPixmap logo(int size, const QColor &color);

// Where the logo came from, for the log line and for the report.
QString logoPath();

// The background this edition ships, named by a one-line file the image writes at
// /usr/share/backgrounds/antar/default-background. The shell asks that file rather
// than carrying a filename of its own, so replacing the shipped background is one
// edit in the image and not a second one here.
QString defaultWallpaperPath();

} // namespace sakhr::assets
