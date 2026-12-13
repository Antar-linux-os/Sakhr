#include "core/theme.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QStandardPaths>
#include <QTextStream>
#include <QColor>
#include <QByteArray>
#include <QFont>
#include <QPalette>
#include <QStringList>
#include <QWidget>

#include "core/settingsstore.h"
#include "core/panetokens.h"
#include "ui/tokens.h"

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

// The light set: the values ui/tokens.h ships with, kept here as the ones to go
// back to. A dark switch that cannot be undone in the same process is a switch
// that needs a restart, and the settings window has to show the change it just
// made.
struct TokenSet
{
    QColor winBg, winBorder, winText, titlebarBg, titlebarBorderBottom, titlebarTitle,
        titlebarDot, toolbarBg, fieldBg, fieldBorder, fieldText, fieldPlaceholder, gridBg,
        sidebarBg, sidebarBorder, sidebarHeading, sidebarItemText, sidebarItemIcon,
        toolbarBorderBottom, toolbarIcon, folderIcon, fileIcon;
};

// The content pane's colours, which the Settings and Files windows draw their
// pages with. Same idea, same switch: they are variables in panetokens.h and the
// dark set is written over them, so a page and its frame change together.
struct PaneSet
{
    QColor paneBg, paneTitle, paneSubtitle, rowDivider, rowLabel, rowDesc, noteBg, noteBorder,
        noteText, fieldFill, fieldBorder, fieldHover, fieldPressed;
};

const PaneSet &lightPane()
{
    static const PaneSet set{pane::paneBg,   pane::paneTitle,  pane::paneSubtitle,
                             pane::rowDivider, pane::rowLabel, pane::rowDesc,
                             pane::noteBg,   pane::noteBorder, pane::noteText,
                             pane::fieldFill, pane::fieldBorder, pane::fieldHover,
                             pane::fieldPressed};
    return set;
}

PaneSet darkPane()
{
    PaneSet set;
    set.paneBg = hex(0x22252a);
    set.paneTitle = hex(0xe9ebee);
    set.paneSubtitle = hex(0x9aa0a7);
    set.rowDivider = hex(0x353a40);
    set.rowLabel = hex(0xe3e6e9);
    set.rowDesc = hex(0x9aa0a7);
    set.noteBg = hex(0x2b2f34);
    set.noteBorder = hex(0x3d4349);
    set.noteText = hex(0xb9bfc6);
    set.fieldFill = hex(0x1b1e22);
    set.fieldBorder = hex(0x3a3f45);
    set.fieldHover = hex(0x2b3036);
    set.fieldPressed = hex(0x24282d);
    return set;
}

void writePane(const PaneSet &set)
{
    pane::paneBg = set.paneBg;
    pane::paneTitle = set.paneTitle;
    pane::paneSubtitle = set.paneSubtitle;
    pane::rowDivider = set.rowDivider;
    pane::rowLabel = set.rowLabel;
    pane::rowDesc = set.rowDesc;
    pane::noteBg = set.noteBg;
    pane::noteBorder = set.noteBorder;
    pane::noteText = set.noteText;
    pane::fieldFill = set.fieldFill;
    pane::fieldBorder = set.fieldBorder;
    pane::fieldHover = set.fieldHover;
    pane::fieldPressed = set.fieldPressed;
}

const TokenSet &lightTokens()
{
    static const TokenSet set{ui::tokens::winBg,       ui::tokens::winBorder,
                              ui::tokens::winText,     ui::tokens::titlebarBg,
                              ui::tokens::titlebarBorderBottom, ui::tokens::titlebarTitle,
                              ui::tokens::titlebarDot, ui::tokens::toolbarBg,
                              ui::tokens::fieldBg,     ui::tokens::fieldBorder,
                              ui::tokens::fieldText,   ui::tokens::fieldPlaceholder,
                              ui::tokens::gridBg,      ui::tokens::sidebarBg,
                              ui::tokens::sidebarBorder, ui::tokens::sidebarHeading,
                              ui::tokens::sidebarItemText, ui::tokens::sidebarItemIcon,
                              ui::tokens::toolbarBorderBottom, ui::tokens::toolbarIcon,
                              ui::tokens::folderIcon, ui::tokens::fileIcon};
    return set;
}

// The dark set. It is the light set's hierarchy turned over: the same order of
// steps, the same separation between a window and its fields, so nothing has to
// be re-laid-out and no text loses its contrast. The greys keep a blue cast,
// which is what the light set has.
TokenSet darkTokens()
{
    TokenSet set;
    set.winBg = hex(0x2b2e33);
    set.winBorder = hex(0x14161a);
    set.winText = hex(0xe6e8ea);
    set.titlebarBg = hex(0x202329);
    set.titlebarBorderBottom = hex(0x14161a);
    set.titlebarTitle = hex(0xe6e8ea);
    set.titlebarDot = hex(0x6f757d);
    set.toolbarBg = hex(0x262a2f);
    set.fieldBg = hex(0x1b1e22);
    set.fieldBorder = hex(0x3a3f45);
    set.fieldText = hex(0xe3e6e9);
    set.fieldPlaceholder = hex(0x8b9198);
    set.gridBg = hex(0x22252a);
    set.sidebarBg = hex(0x1d2024);
    set.sidebarBorder = hex(0x14161a);
    set.sidebarHeading = hex(0x8b9198);
    set.sidebarItemText = hex(0xd3d7db);
    set.sidebarItemIcon = hex(0xa9aeb4);
    set.toolbarBorderBottom = hex(0x3a3f45);
    set.toolbarIcon = hex(0xc2c8ce);
    set.folderIcon = hex(0xb9bfc6);
    set.fileIcon = hex(0xb9bfc6);
    return set;
}

void writeTokens(const TokenSet &set)
{
    ui::tokens::winBg = set.winBg;
    ui::tokens::winBorder = set.winBorder;
    ui::tokens::winText = set.winText;
    ui::tokens::titlebarBg = set.titlebarBg;
    ui::tokens::titlebarBorderBottom = set.titlebarBorderBottom;
    ui::tokens::titlebarTitle = set.titlebarTitle;
    ui::tokens::titlebarDot = set.titlebarDot;
    ui::tokens::toolbarBg = set.toolbarBg;
    ui::tokens::fieldBg = set.fieldBg;
    ui::tokens::fieldBorder = set.fieldBorder;
    ui::tokens::fieldText = set.fieldText;
    ui::tokens::fieldPlaceholder = set.fieldPlaceholder;
    ui::tokens::gridBg = set.gridBg;
    ui::tokens::sidebarBg = set.sidebarBg;
    ui::tokens::sidebarBorder = set.sidebarBorder;
    ui::tokens::sidebarHeading = set.sidebarHeading;
    ui::tokens::sidebarItemText = set.sidebarItemText;
    ui::tokens::sidebarItemIcon = set.sidebarItemIcon;
    ui::tokens::toolbarBorderBottom = set.toolbarBorderBottom;
    ui::tokens::toolbarIcon = set.toolbarIcon;
    ui::tokens::folderIcon = set.folderIcon;
    ui::tokens::fileIcon = set.fileIcon;
}

// The two values the person chose, held for this process. They are read by the
// accessors below on every paint, so a change needs no window rebuilt.
bool g_dark = false;
bool g_lightDesktop = false;
QColor g_accent;

// A colour that reads on both the light and the dark surface: white on the
// accent for a selected row, which is what Windows 10 does with its own accent.
QColor accentText(const QColor &on)
{
    Q_UNUSED(on);
    return QColor(0xff, 0xff, 0xff);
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
QColor rowSelected()
{
    // The start menu's selected row wears the accent, the way a Windows 10 menu
    // does, at an alpha that keeps the row's own label readable on the dark
    // menu. With no accent chosen this is the token's own rgba(255,255,255,.06).
    if (g_accent.isValid()) {
        QColor tint = g_accent;
        tint.setAlpha(120);
        return tint;
    }
    return QColor(255, 255, 255, 15);
}
QColor menuSeparator() { return hex(0x3d4147); }
QColor powerBtnBg() { return hex(0x34383d); }
QColor powerBtnBorder() { return hex(0x45494f); }
QColor powerIcon() { return hex(0xb9bec4); }
QColor powerLabel() { return hex(0xa9aeb4); }

QColor tileIcon() { return g_lightDesktop ? hex(0x3d4146) : hex(0xc6cbd1); }
QColor tileLabel() { return g_lightDesktop ? hex(0x2b2d30) : hex(0xc9ced4); }
QColor tileBg()
{
    return g_lightDesktop ? QColor(0, 0, 0, 18) : QColor(255, 255, 255, 26);
}
QColor tileHoverBg()
{
    return g_lightDesktop ? QColor(0, 0, 0, 30) : QColor(255, 255, 255, 36);
}
QColor tileSelectedBg()
{
    if (g_accent.isValid()) {
        QColor tint = g_accent;
        tint.setAlpha(g_lightDesktop ? 140 : 110);
        return tint;
    }
    return g_lightDesktop ? QColor(0, 0, 0, 40) : QColor(255, 255, 255, 44);
}
QColor tileBorder()
{
    return g_lightDesktop ? QColor(0, 0, 0, 26) : QColor(255, 255, 255, 26);
}

// The window frame is drawn from the same table as the applications' own
// surfaces, so the dark set moves the title bar and the body together and there
// is never a dark bar over a light page.
QColor windowTitlebar() { return ui::tokens::titlebarBg; }
QColor windowTitlebarBorderBottom() { return ui::tokens::titlebarBorderBottom; }
QColor windowTitlebarTitle() { return ui::tokens::titlebarTitle; }
QColor windowTitlebarDot() { return ui::tokens::titlebarDot; }
QColor windowBorder() { return ui::tokens::winBorder; }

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

bool darkMode()
{
    return g_dark;
}

void setDesktopBackgroundIsLight(bool light)
{
    g_lightDesktop = light;
}

bool desktopBackgroundIsLight()
{
    return g_lightDesktop;
}

QColor defaultAccent()
{
    // Windows 10's own selection blue (#0078D7). The edition's premise is that
    // a person coming from Windows finds what they expect, and this is the
    // colour a selected row is on that system.
    return QColor(0x00, 0x78, 0xd7);
}

QColor accent()
{
    return g_accent.isValid() ? g_accent : defaultAccent();
}

void applyAppearance(bool dark, const QString &accentHex)
{
    // Force the light set to be captured now, while the tokens still hold it.
    // Capturing it lazily on the first switch back would capture whatever the
    // last switch left behind, and the light theme would come back dark.
    (void)lightTokens();
    (void)lightPane();
    g_dark = dark;
    if (dark) {
        writeTokens(darkTokens());
        writePane(darkPane());
    } else {
        writeTokens(lightTokens());
        writePane(lightPane());
    }

    // The selected row: the accent, and white on it. Both are tokens the
    // windows read while they paint, so this is the whole of the change.
    const QColor chosen = accentHex.isEmpty() ? defaultAccent() : QColor(accentHex);
    g_accent = chosen.isValid() ? chosen : defaultAccent();
    ui::tokens::sidebarItemSelectedBg = g_accent;
    ui::tokens::sidebarItemSelectedFg = accentText(g_accent);

    applyOpenboxTheme(dark);
    applyKdeScheme(dark);
}

// A KDE application draws its own chrome. konsole's toolbar, menu bar and dialogs
// are painted from a palette the application reads itself, not from the window
// manager's decoration, so the dark switch stopped at the frame: a dark title bar
// sat over a light toolbar, which reads as unfinished. The palette is named in
// ~/.config/kdeglobals, and the plugin that reads it is named for the child
// process in launcher.cpp - only when the mode is dark, so a light session is
// exactly the session it was before this existed.
void applyKdeScheme(bool dark)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    if (dir.isEmpty())
        return;
    QDir().mkpath(dir);
    const QString path = dir + QStringLiteral("/kdeglobals");
    const QString wanted = dark ? QStringLiteral("SakhrDark") : QStringLiteral("SakhrLight");

    QStringList lines;
    QFile in(path);
    if (in.open(QIODevice::ReadOnly | QIODevice::Text)) {
        lines = QString::fromUtf8(in.readAll()).split(QLatin1Char('\n'));
        in.close();
    }

    // Only the one line is touched: the file is shared with anything else that
    // writes it, and a whole-file rewrite would drop what is not ours.
    int section = -1;
    int keyLine = -1;
    for (int i = 0; i < lines.size(); ++i) {
        const QString line = lines.at(i).trimmed();
        if (line.startsWith(QLatin1Char('[')) && line.endsWith(QLatin1Char(']'))) {
            section = (line == QLatin1String("[General]")) ? i : -1;
            continue;
        }
        if (section >= 0 && line.startsWith(QLatin1String("ColorScheme="))) {
            keyLine = i;
            break;
        }
    }

    if (keyLine >= 0) {
        if (lines.at(keyLine).trimmed() == QLatin1String("ColorScheme=") + wanted)
            return;
        lines[keyLine] = QStringLiteral("ColorScheme=") + wanted;
    } else if (section >= 0) {
        lines.insert(section + 1, QStringLiteral("ColorScheme=") + wanted);
    } else {
        if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
            lines.append(QString());
        lines.append(QStringLiteral("[General]"));
        lines.append(QStringLiteral("ColorScheme=") + wanted);
        lines.append(QString());
    }

    QFile out(path);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return;
    QTextStream stream(&out);
    stream << lines.join(QLatin1Char('\n'));
}

void applyOpenboxTheme(bool dark)
{
    // The running window manager's own config file, from its own command line:
    // the session writes it to a runtime path, and a copy typed here would be a
    // file openbox never reads (the mistake that cost a walk on 12 December).
    QString configFile;
    const QDir proc(QStringLiteral("/proc"));
    for (const QString &entry : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile cmdline(proc.filePath(entry) + QStringLiteral("/cmdline"));
        if (!cmdline.open(QIODevice::ReadOnly))
            continue;
        const QList<QByteArray> parts = cmdline.readAll().split('\0');
        if (parts.isEmpty() || !parts.first().endsWith("openbox"))
            continue;
        for (int i = 1; i < parts.size(); ++i) {
            if (parts.at(i) == "--config-file" && i + 1 < parts.size())
                configFile = QString::fromLocal8Bit(parts.at(i + 1));
        }
        break;
    }
    if (configFile.isEmpty())
        return; // the Wayland session: labwc reads the theme itself

    QFile file(configFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QString text = QString::fromUtf8(file.readAll());
    file.close();

    const QString wanted = dark ? QStringLiteral("SakhrDark") : QStringLiteral("Sakhr");
    // The first <name> inside <theme> is the decoration theme. Nothing else in the
    // file uses that element name.
    const int themeAt = text.indexOf(QStringLiteral("<theme>"));
    if (themeAt < 0)
        return;
    const int nameAt = text.indexOf(QStringLiteral("<name>"), themeAt);
    if (nameAt < 0)
        return;
    const int nameEnd = text.indexOf(QStringLiteral("</name>"), nameAt);
    if (nameEnd < 0)
        return;
    const QString current = text.mid(nameAt + 6, nameEnd - nameAt - 6);
    if (current == wanted)
        return;

    text.replace(nameAt, nameEnd - nameAt + 7, QStringLiteral("<name>%1</name>").arg(wanted));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        return;
    QTextStream out(&file);
    out << text;
    file.close();

    // openbox re-reads its configuration on this signal.
    QProcess::startDetached(QStringLiteral("openbox"), {QStringLiteral("--reconfigure")});
}

void applyAppearanceFromSettings()
{
    SettingsStore store;
    applyAppearance(store.darkMode(), store.accentColor());
}

void applyApplicationDefaults(QApplication &app)
{
    // Before the palette is read: the tokens are what it is read from.
    applyAppearanceFromSettings();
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
