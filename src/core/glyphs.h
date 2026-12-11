#pragma once

#include <QColor>
#include <QRectF>

class QPainter;
class QIcon;

namespace sakhr {

// The shell draws its own glyphs instead of shipping an icon theme: the same
// mark on every distro, no dependency, and nothing to scale at startup on a
// weak machine.
enum class Glyph {
    Files,
    Browser,
    Music,
    Terminal,
    Settings,
    Store,
    Grid,
    Clock,
    Hash,
    Palm,
    Wifi,
    Volume,
    Power,
    Restart,
    Lock,
    Search,
    Dot,
};

void paintGlyph(QPainter &painter, Glyph glyph, const QRectF &rect, const QColor &color);

// The same mark as a QIcon, for the widgets that want an icon rather than a painter.
QIcon makeGlyphIcon(Glyph glyph, int size, const QColor &color);

} // namespace sakhr
