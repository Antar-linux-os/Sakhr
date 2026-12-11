#include "core/theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStringList>
#include <QWidget>

namespace sakhr::theme {
namespace {

QColor hex(int rgb)
{
    return QColor((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
}

} // namespace

// Tokens: background and screen flat #000000, no gradient, no vignette.
QColor background() { return QColor(0, 0, 0); }

QColor panelBg() { return hex(0x1c1e20); }
QColor panelBorderTop() { return hex(0x34373b); }
QColor startButtonBg() { return hex(0x2c2f32); }
QColor startButtonBorder() { return hex(0x3d4146); }
QColor pinnedIcon() { return hex(0xb4b9bf); }
QColor taskBg() { return hex(0x2a2d31); }
QColor taskBorder() { return hex(0x3a3e43); }
QColor taskIcon() { return hex(0xb9bec4); }
QColor taskLabel() { return hex(0xc6cbd1); }
QColor clockTime() { return hex(0xe3e6e9); }
QColor clockDate() { return hex(0x8f959b); }
QColor trayIcon() { return hex(0x9aa0a6); }

QColor menuBg() { return hex(0x232528); }
QColor menuBorder() { return hex(0x373a3f); }
QColor menuName() { return hex(0xe7eaed); }
QColor menuVersion() { return hex(0x7f858b); }
QColor searchBg() { return hex(0x2a2d31); }
QColor searchBorder() { return hex(0x3b3f44); }
QColor searchPlaceholder() { return hex(0x868c93); }
QColor rowIcon() { return hex(0xb6bbc1); }
QColor rowLabel() { return hex(0xd3d7db); }
QColor rowChevron() { return hex(0x767c83); }
QColor rowSelected() { return QColor(255, 255, 255, 15); } // rgba(255,255,255,.06)
QColor menuSeparator() { return hex(0x33363a); }
QColor powerBtnBg() { return hex(0x2a2d31); }
QColor powerBtnBorder() { return hex(0x363940); }
QColor powerIcon() { return hex(0xb9bec4); }
QColor powerLabel() { return hex(0xa9aeb4); }

QColor tileIcon() { return hex(0xc6cbd1); }
QColor tileLabel() { return hex(0xc9ced4); }
QColor tileSelectedBg() { return QColor(255, 255, 255, 14); } // rgba(255,255,255,.055)

QColor windowTitlebar() { return hex(0xd9dbde); }
QColor windowTitlebarTitle() { return hex(0x3a3d41); }
QColor windowTitlebarDot() { return hex(0xa8adb3); }
QColor windowBorder() { return hex(0x9ea3a9); }

QColor withTransparency(const QColor &solid, int transparencyPercent)
{
    QColor out = solid;
    const int clamped = qBound(0, transparencyPercent, 100);
    out.setAlpha(255 - (clamped * 3) / 4);
    return out;
}

QFont arabicFont(int pixelSize, int weight)
{
    QFont font;
    font.setFamilies(QStringList{QStringLiteral("Noto Sans Arabic UI"),
                                 QStringLiteral("Noto Sans Arabic"),
                                 QStringLiteral("DejaVu Sans")});
    font.setPixelSize(pixelSize);
    font.setWeight(static_cast<QFont::Weight>(weight));
    return font;
}

void applyApplicationDefaults(QApplication &app)
{
    app.setLayoutDirection(Qt::RightToLeft);
    app.setFont(arabicFont(12));

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, background());
    palette.setColor(QPalette::WindowText, rowLabel());
    palette.setColor(QPalette::Base, menuBg());
    palette.setColor(QPalette::Text, rowLabel());
    palette.setColor(QPalette::Button, searchBg());
    palette.setColor(QPalette::ButtonText, rowLabel());
    palette.setColor(QPalette::Highlight, rowSelected());
    palette.setColor(QPalette::HighlightedText, rowLabel());
    app.setPalette(palette);
}

void applyLayoutDirection(QWidget *widget)
{
    if (widget)
        widget->setLayoutDirection(Qt::RightToLeft);
}

} // namespace sakhr::theme
