#pragma once

#include <QColor>
#include <QFont>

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

void applyApplicationDefaults(QApplication &app);
void applyLayoutDirection(QWidget *widget);

} // namespace sakhr::theme
