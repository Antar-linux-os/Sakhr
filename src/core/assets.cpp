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

} // namespace sakhr::assets
