#include <QApplication>
#include <QCommandLineParser>
#include <QTextStream>

#include "core/theme.h"
#include "trashwindow.h"

using namespace sakhr;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-trash"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    theme::applyApplicationDefaults(app);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("سلة المحذوفات"));
    parser.addHelpOption();
    // The probe's read: print what the trash holds and where each item came
    // from, then leave. It reads the same directories the window reads, so a
    // walk can compare the line against the frame instead of trusting it.
    QCommandLineOption stateOption(QStringLiteral("state"),
                                   QStringLiteral("Print the trash state and exit."));
    parser.addOption(stateOption);
    parser.process(app);

    if (parser.isSet(stateOption)) {
        QTextStream out(stdout);
        out << TrashWindow::stateLine() << Qt::endl;
        return 0;
    }

    TrashWindow window;
    window.show();
    return app.exec();
}
