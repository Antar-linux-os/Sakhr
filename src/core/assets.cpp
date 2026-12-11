#include "core/assets.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QImage>
#include <QStringList>

namespace sakhr::assets {
namespace {

constexpr auto kFileName = "/wallpaper.jpg";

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

} // namespace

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

QPixmap emblemTinted(int size, const QColor &color)
{
    const Image picture = wallpaper();
    if (picture.isNull())
        return QPixmap();

    const QImage source = picture.pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    // Straight alpha while the pixels are written, premultiplied only at the end:
    // setPixel takes the format's own byte order, and qRgba is straight.
    QImage out(source.size(), QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    for (int y = 0; y < source.height(); ++y) {
        for (int x = 0; x < source.width(); ++x) {
            const QRgb pixel = source.pixel(x, y);
            const int alpha = qMax(qMax(qRed(pixel), qGreen(pixel)), qBlue(pixel));
            out.setPixel(x, y, qRgba(color.red(), color.green(), color.blue(), alpha));
        }
    }
    return QPixmap::fromImage(
        out.convertToFormat(QImage::Format_ARGB32_Premultiplied)
            .scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

} // namespace sakhr::assets
