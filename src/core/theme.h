#pragma once

#include <QColor>
#include <QFont>

class QApplication;
class QWidget;

namespace sakhr::theme {

// The grey palette from the mockups, in one place. Weak-device mode does not
// change the hues, only how much of them is drawn: it drops transparency and
// animation, so the surfaces come out solid.
QColor background();
QColor panelSurface(int transparencyPercent);
QColor menuSurface(int transparencyPercent);
QColor tile();
QColor tileHover();
QColor tileSelected();
QColor text();
QColor textMuted();
QColor line();

QColor withTransparency(const QColor &solid, int transparencyPercent);

// Arabic first. Falls back through the families a distro is likely to carry.
QFont arabicFont(int pixelSize, int weight = QFont::Normal);

// RTL from the first element to the last, and the font every surface shares.
void applyApplicationDefaults(QApplication &app);
void applyLayoutDirection(QWidget *widget);

} // namespace sakhr::theme
