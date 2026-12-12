#pragma once

#include <QColor>
#include <QPixmap>
#include <QString>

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

// The interface's one logo, lifted to a flat tint at the size asked for: the
// artwork's own luminance is the alpha, so it drops onto the button with no
// black box. data/logo.png is the logo the owner sent; when that file is missing the
// same mark is taken from the wallpaper instead, so an old install still draws.
QPixmap logo(int size, const QColor &color);

// Where the logo came from, for the log line and for the report.
QString logoPath();

} // namespace sakhr::assets
