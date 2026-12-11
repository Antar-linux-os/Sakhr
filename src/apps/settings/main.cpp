#include <QApplication>
#include <QLabel>
#include <QVBoxLayout>

#include "core/framewindow.h"
#include "core/theme.h"

using namespace sakhr;

// The first window that wears our own frame. The eleven Windows sections
// arrive in week 4; this one exists so the frame has a real host, and so the
// frame probe has a real window to check.
int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("DISPLAY") && qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("sakhr-settings"));
    QApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    theme::applyApplicationDefaults(app);

    FrameWindow window(QStringLiteral("الإعدادات"));
    window.resize(720, 480);

    auto *body = new QVBoxLayout(window.contentArea());
    body->setContentsMargins(28, 24, 28, 24);
    body->setSpacing(14);

    auto *heading = new QLabel(QStringLiteral("الإعدادات"), window.contentArea());
    heading->setFont(theme::arabicFont(20, QFont::DemiBold));
    body->addWidget(heading);

    auto *note = new QLabel(
        QStringLiteral("الأبواب الأحد عشر بترتيب ويندوز هتيجي في الأسبوع الرابع. "
                       "اللي شغال دلوقتي: التخصيص، النظام، الوقت واللغة."),
        window.contentArea());
    note->setFont(theme::arabicFont(12));
    note->setWordWrap(true);
    note->setLayoutDirection(Qt::RightToLeft);
    body->addWidget(note);
    body->addStretch(1);

    window.show();
    return app.exec();
}
