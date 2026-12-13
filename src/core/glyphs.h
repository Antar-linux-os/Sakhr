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
    // Added for the Settings app's category list, and for the two marks the
    // file manager needed: a muted cross on a tab and a line triangle on a
    // dialog. Drawn here, like the rest, so neither window needs an icon theme.
    Sun,
    Contrast,
    Desktop,
    Globe,
    Person,
    Close,
    Warning,
    // The file manager's own set: the same stroke, the same 24x24 box, so the
    // window and the shell read as one hand. Added here rather than in the app
    // so there is still one icon style in the tree.
    Folder,
    FilePage,
    Home,
    Download,
    Documents,
    Image,
    Video,
    Disk,
    ChevronLeft,
    ChevronRight,
    Menu,
    // The trash can, for the desktop tile and the file manager's sidebar row
    // that both lead to سلة المهملات.
    Trash,
};

void paintGlyph(QPainter &painter, Glyph glyph, const QRectF &rect, const QColor &color);

// The same mark as a QIcon, for the widgets that want an icon rather than a painter.
QIcon makeGlyphIcon(Glyph glyph, int size, const QColor &color);

} // namespace sakhr
