#include <QApplication>
#include <QDir>
#include <QStandardPaths>

#include <cstdio>

#include "core/packages.h"
#include "selftest.h"

using namespace sakhr;

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-store"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));

    const QStringList arguments = app.arguments();
    if (arguments.contains(QStringLiteral("--version"))) {
        std::printf("sakhr-store %s (apk: %s)\n", qUtf8Printable(QApplication::applicationVersion()),
                    packages::available() ? qUtf8Printable(packages::tool()) : "none");
        return 0;
    }
    if (arguments.contains(QStringLiteral("--selftest"))) {
        const int index = arguments.indexOf(QStringLiteral("--selftest"));
        const QString root = index + 1 < arguments.size()
                                 ? arguments.at(index + 1)
                                 : QDir::tempPath() + QStringLiteral("/sakhr-store-check");
        return store::runSelfTest(root);
    }

    // The window itself is next: the frame, the category list, the search and
    // the two changes. Until it exists, say so rather than opening an empty
    // window that looks finished.
    std::fprintf(stderr,
                 "sakhr-store: the window is not built yet. --version and --selftest work.\n");
    return 0;
}
