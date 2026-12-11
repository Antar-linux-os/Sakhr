#include <QApplication>
#include <QCommandLineParser>
#include <QTextStream>

#include "core/theme.h"
#include "processlist.h"
#include "taskwindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-taskmanager"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    QApplication::setLayoutDirection(Qt::RightToLeft);

    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("مدير المهام: what is running, what it costs, and how to stop it."));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption dump(
        QStringLiteral("dump"),
        QStringLiteral("Print the process table as TSV and exit. The build uses it."));
    parser.addOption(dump);
    parser.process(app);

    if (parser.isSet(dump)) {
        // The same reading the window draws, printed: a build can check what the
        // window would show without a screen.
        sakhr::ProcessList list;
        list.read(); // the first call only fills the counters
        QTextStream out(stdout);
        for (const sakhr::ProcessInfo &process : list.read())
            out << process.pid << '\t' << process.name << '\t' << process.state << '\t'
                << process.rssKb << '\t' << QString::number(process.cpuPercent, 'f', 2) << Qt::endl;
        return 0;
    }

    sakhr::TaskWindow window;
    window.show();
    return app.exec();
}
