#include "core/theme.h"

#include <QApplication>
#include <QByteArray>
#include <QFont>
#include <QPalette>
#include <QStringList>
#include <QWidget>

namespace sakhr::theme {
namespace {

// The desktop's field is the wallpaper's own black, and the mockup's grey
// surfaces were drawn against a dark grey. On pure black the token values lose
// their separation: rgba(255,255,255,.055) lands on #0e0e0e and the tiles stop
// reading as tiles. Every surface below is the token lifted by one step so the
// hierarchy survives the black, not the token's own hex.
QColor hex(int rgb)
{
    return QColor((rgb >> 16) & 0xff, (rgb >> 8) & 0xff, rgb & 0xff);
}

} // namespace

// Tokens: background and screen flat #000000, no gradient, no vignette.
QColor background() { return QColor(0, 0, 0); }

QColor panelBg() { return hex(0x22252a); }
QColor panelBorderTop() { return hex(0x3c4147); }
QColor startButtonBg() { return hex(0x34383d); }
QColor startButtonBorder() { return hex(0x474c52); }
QColor pinnedIcon() { return hex(0xb4b9bf); }
QColor taskBg() { return hex(0x33373c); }
QColor taskBorder() { return hex(0x44494f); }
QColor taskIcon() { return hex(0xb9bec4); }
QColor taskLabel() { return hex(0xc6cbd1); }
QColor clockTime() { return hex(0xe3e6e9); }
QColor clockDate() { return hex(0x8f959b); }
QColor trayIcon() { return hex(0x9aa0a6); }

QColor menuBg() { return hex(0x2b2e33); }
QColor menuBorder() { return hex(0x43474d); }
QColor menuName() { return hex(0xe7eaed); }
QColor menuVersion() { return hex(0x7f858b); }
QColor searchBg() { return hex(0x34383d); }
QColor searchBorder() { return hex(0x474c52); }
QColor searchPlaceholder() { return hex(0x868c93); }
QColor rowIcon() { return hex(0xb6bbc1); }
QColor rowLabel() { return hex(0xd3d7db); }
QColor rowChevron() { return hex(0x767c83); }
QColor rowSelected() { return QColor(255, 255, 255, 15); } // rgba(255,255,255,.06)
QColor menuSeparator() { return hex(0x3d4147); }
QColor powerBtnBg() { return hex(0x34383d); }
QColor powerBtnBorder() { return hex(0x45494f); }
QColor powerIcon() { return hex(0xb9bec4); }
QColor powerLabel() { return hex(0xa9aeb4); }

QColor tileIcon() { return hex(0xc6cbd1); }
QColor tileLabel() { return hex(0xc9ced4); }
QColor tileBg() { return QColor(255, 255, 255, 26); }         // rgba(255,255,255,.10)
QColor tileHoverBg() { return QColor(255, 255, 255, 36); }    // rgba(255,255,255,.14)
QColor tileSelectedBg() { return QColor(255, 255, 255, 44); } // rgba(255,255,255,.17)
QColor tileBorder() { return QColor(255, 255, 255, 26); }     // rgba(255,255,255,.10)

QColor windowTitlebar() { return hex(0xd9dbde); }
QColor windowTitlebarBorderBottom() { return hex(0xb8bcc1); }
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

// The direction and the typeface follow the language, the same way the window manager's
// caption order does, because the language is chosen per install and both of these are facts
// about how the person reads. They used to be constants: every session was right to left with
// an Arabic family list first, so an English install would have got a mirrored desktop drawn in
// a font chosen for Arabic.
//
// The variable is read here rather than QLocale::system() because QLocale is built on
// setlocale, and setlocale depends on a locale path the session sets; the variable the session
// set is the thing this program can actually see.
QByteArray sessionLanguage()
{
    QByteArray tag = qgetenv("LANGUAGE");
    if (tag.isEmpty())
        tag = qgetenv("LANG");
    tag = tag.split(':').value(0);
    const int dot = tag.indexOf('.');
    if (dot > 0)
        tag = tag.left(dot);
    if (dot == 0)
        tag.clear();
    return tag;
}

bool readsRightToLeft()
{
    const QByteArray tag = sessionLanguage().toLower();
    if (tag.isEmpty() || tag == "c" || tag == "posix")
        return false;
    const QByteArray primary = tag.split('_').value(0);
    static const char *const rtl[] = {"ar", "arc", "ckb", "dv", "fa", "he", "iw", "ku",
                                      "nqo", "ps", "sd", "ug", "ur", "yi"};
    for (const char *code : rtl) {
        if (primary == QByteArray(code))
            return true;
    }
    return false;
}

QFont arabicFont(int pixelSize, int weight)
{
    QFont font;
    if (readsRightToLeft()) {
        font.setFamilies(QStringList{QStringLiteral("Noto Sans Arabic UI"),
                                     QStringLiteral("Noto Sans Arabic"),
                                     QStringLiteral("DejaVu Sans")});
    } else {
        font.setFamilies(QStringList{QStringLiteral("Noto Sans"),
                                     QStringLiteral("DejaVu Sans"),
                                     QStringLiteral("Noto Sans Arabic UI")});
    }
    font.setPixelSize(pixelSize);
    font.setWeight(static_cast<QFont::Weight>(weight));
    return font;
}

void applyApplicationDefaults(QApplication &app)
{
    app.setLayoutDirection(readsRightToLeft() ? Qt::RightToLeft : Qt::LeftToRight);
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
