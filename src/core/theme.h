#pragma once

#include <QColor>
#include <QFont>
#include <QString>

class QApplication;
class QWidget;

namespace sakhr::theme {

// Every value here is a token from docs/design-tokens.md. Nothing is invented:
// where the mockup has no value, the surface keeps the plain default and the
// gap is listed in the report instead of being filled in.

// The desktop is the wallpaper's own field; see assets::wallpaper().
QColor background();

// Bottom panel
QColor panelBg();
QColor panelBorderTop();
QColor startButtonBg();
QColor startButtonBorder();
QColor pinnedIcon();
QColor taskBg();
QColor taskBorder();
QColor taskIcon();
QColor taskLabel();
QColor clockTime();
QColor clockDate();
QColor trayIcon();

// Start menu
QColor menuBg();
QColor menuBorder();
QColor menuName();
QColor menuVersion();
QColor searchBg();
QColor searchBorder();
QColor searchPlaceholder();
QColor rowIcon();
QColor rowLabel();
QColor rowChevron();
QColor rowSelected();
QColor menuSeparator();
QColor powerBtnBg();
QColor powerBtnBorder();
QColor powerIcon();
QColor powerLabel();

// Right icon column
QColor tileIcon();
QColor tileLabel();
QColor tileBg();
QColor tileHoverBg();
QColor tileSelectedBg();
QColor tileBorder();

// Windows, light grey
QColor windowTitlebar();
QColor windowTitlebarBorderBottom();
QColor windowTitlebarTitle();
QColor windowTitlebarDot();
QColor windowBorder();

// Surfaces keep a flat fill; the mockup has no transparency anywhere on them.
QColor withTransparency(const QColor &solid, int transparencyPercent);

// True when the session reads right to left. The language decides it, and it is exported
// because the window's own controls follow the same rule as the window manager's caption:
// close outermost when the person reads right to left, close innermost otherwise.
bool readsRightToLeft();

QFont arabicFont(int pixelSize, int weight = QFont::Normal);

// ---- appearance: the two things the person can change ----------------------
//
// The concept's light grey is the default and stays the default. On top of it
// the person may choose a dark set of surfaces and one accent colour, and both
// are written into the settings file, so they come back after a logout and
// after a reboot. The values live here rather than in each window because every
// surface in the edition already asks this file for its colours.
//
// What this can reach: the shell (panel, start menu, quick settings, desktop
// tiles), the window frame, and every application surface drawn from
// ui::tokens. What it cannot reach: the parts of an application that draw with
// a colour of their own (a thumbnail's frame, a chart), and the openbox theme
// under a window that is not ours.
void applyAppearance(bool dark, const QString &accentHex);
// Reads $XDG_CONFIG_HOME/sakhr/settings.conf and applies it. Every program that
// draws a surface calls this once, before it builds a widget.
void applyAppearanceFromSettings();
bool darkMode();
// The window manager draws the frame of every window that is not ours, so the
// decoration has to change with the mode or a dark desktop gets a light frame
// around every program it starts. This rewrites the theme name in the running
// openbox's own config file and asks it to reconfigure; with no openbox (the
// Wayland session) it does nothing.
void applyOpenboxTheme(bool dark);

// Names the KDE colour scheme for the mode in ~/.config/kdeglobals. It is the
// half of the switch that reaches the applications that draw their own chrome;
// the frame is the other half. See launcher.cpp for how a child is told to read it.
void applyKdeScheme(bool dark);
// Whether the desktop's picture is light. The tiles' labels and their box are
// drawn for a dark wallpaper (the emblem is black); on a light picture that text
// is invisible, so the same values flip to dark ink and a faint dark box. The
// desktop decides this from the picture it is about to draw, so choosing the
// white wallpaper in «الألوان» does not leave the icons unreadable.
void setDesktopBackgroundIsLight(bool light);
bool desktopBackgroundIsLight();
QColor accent();
// The accent the edition ships with when the person has not chosen one:
// Windows 10's own selection blue.
QColor defaultAccent();

void applyApplicationDefaults(QApplication &app);
void applyLayoutDirection(QWidget *widget);

} // namespace sakhr::theme
