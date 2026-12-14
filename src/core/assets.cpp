#include "core/assets.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QStringList>

namespace sakhr::assets {
namespace {

constexpr auto kFileName = "/wallpaper.jpg";
constexpr auto kLogoName = "/logo.png";

QString findLogo()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        qEnvironmentVariable("SAKHR_LOGO"),
        appDir + QStringLiteral("/../../data") + QLatin1String(kLogoName),   // running from a build tree
        appDir + QStringLiteral("/../share/sakhr") + QLatin1String(kLogoName), // installed beside the binary
        QStringLiteral(SAKHR_DATA_DIR) + QLatin1String(kLogoName),           // the configured data dir
    };
    for (const QString &candidate : candidates) {
        if (!candidate.isEmpty() && QFileInfo::exists(candidate))
            return candidate;
    }
    return QString();
}

QString findWallpaper()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        qEnvironmentVariable("SAKHR_WALLPAPER"),
        appDir + QStringLiteral("/../../data") + QLatin1String(kFileName),   // running from a build tree
        appDir + QStringLiteral("/../share/sakhr") + QLatin1String(kFileName), // installed beside the binary
        QStringLiteral(SAKHR_DATA_DIR) + QLatin1String(kFileName),           // the configured data dir
    };
    for (const QString &candidate : candidates) {
        if (!candidate.isEmpty() && QFileInfo::exists(candidate))
            return candidate;
    }
    return QString();
}

// The same three places the emblem is looked for, with the directory that holds
// the choices beside it.
QStringList wallpaperDirectories()
{
    const QString appDir = QCoreApplication::applicationDirPath();
    return {
        appDir + QStringLiteral("/../../data/wallpapers"),        // running from a build tree
        appDir + QStringLiteral("/../share/sakhr/wallpapers"),    // installed beside the binary
        QStringLiteral(SAKHR_DATA_DIR) + QStringLiteral("/wallpapers"),
    };
}

} // namespace

QVector<Wallpaper> shippedWallpapers()
{
    QVector<Wallpaper> found;
    for (const QString &dir : wallpaperDirectories()) {
        const QDir directory(dir);
        if (!directory.exists())
            continue;
        const QStringList names = directory.entryList({QStringLiteral("*.jpg"),
                                                       QStringLiteral("*.jpeg"),
                                                       QStringLiteral("*.png")},
                                                      QDir::Files, QDir::Name);
        for (const QString &name : names) {
            Wallpaper picture;
            picture.name = QFileInfo(name).completeBaseName();
            picture.path = directory.absoluteFilePath(name);
            found.append(picture);
        }
        // The first directory that has pictures wins: the build tree when there is
        // one, the installed copy otherwise. Two rows of the same pictures would
        // be worse than none.
        if (!found.isEmpty())
            break;
    }
    return found;
}

QString wallpaperPath()
{
    static const QString path = findWallpaper();
    return path;
}

Image wallpaper()
{
    static const Image image = []() {
        Image result;
        const QString path = wallpaperPath();
        if (path.isEmpty())
            return result;
        const QImage source(path);
        if (source.isNull())
            return result;
        result.pixmap = QPixmap::fromImage(source);
        // The picture is the emblem on its own black field. Matching the desktop
        // to that corner colour means the emblem sits on its field with no seam,
        // and a replacement picture still lands on its own background.
        result.background = source.pixelColor(0, 0);
        return result;
    }();
    return image;
}

QString defaultWallpaperPath()
{
    QFile listing(QStringLiteral("/usr/share/backgrounds/antar/default-background"));
    if (!listing.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    while (!listing.atEnd()) {
        const QString line = QString::fromUtf8(listing.readLine()).trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        if (QFileInfo::exists(line))
            return line;
    }
    return QString();
}

QString logoPath()
{
    static const QString path = findLogo();
    return path;
}

QPixmap logo(int size, const QColor &color)
{
    // The logo file is the mark on transparency. Without it, the wallpaper's own
    // copy of the same drawing is used, which is what the button used before.
    QImage source;
    const QString path = logoPath();
    if (!path.isEmpty()) {
        const QImage file(path);
        if (!file.isNull())
            source = file.convertToFormat(QImage::Format_ARGB32);
    }
    const bool fromWallpaper = source.isNull();
    if (fromWallpaper) {
        const Image picture = wallpaper();
        if (picture.isNull())
            return QPixmap();
        source = picture.pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    }
    // Straight alpha while the pixels are written, premultiplied only at the end:
    // setPixel takes the format's own byte order, and qRgba is straight.
    QImage out(source.size(), QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    for (int y = 0; y < source.height(); ++y) {
        for (int x = 0; x < source.width(); ++x) {
            const QRgb pixel = source.pixel(x, y);
            // The logo file already carries its own alpha; the wallpaper carries
            // the mark as brightness on black, so there the luminance is alpha.
            const int alpha = fromWallpaper ? qMax(qMax(qRed(pixel), qGreen(pixel)), qBlue(pixel))
                                            : qAlpha(pixel);
            out.setPixel(x, y, qRgba(color.red(), color.green(), color.blue(), alpha));
        }
    }
    return QPixmap::fromImage(
        out.convertToFormat(QImage::Format_ARGB32_Premultiplied)
            .scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

} // namespace sakhr::assets
