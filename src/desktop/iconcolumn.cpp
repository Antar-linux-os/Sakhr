#include "desktop/iconcolumn.h"

#include <QEnterEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>
#include <QStringList>

#include "core/theme.h"

namespace sakhr {
namespace {

// Wide enough for the longest label the column carries, «سلة المحذوفات». At 92 the
// first letters were cut off the right edge: the label is drawn centred in the tile
// width with no wrapping, so a name longer than the tile loses its beginning, which
// in Arabic is the end of the line - the frame showed «ة المحذوفات».
constexpr int kTileWidth = 124;
// Tall enough for the Arabic descenders (المتجر, سلة المحذوفات) under the label.
// The box inside it is 64, not 44: the settings mark he sent - a gear with a circle
// and a wrench inside it - has three shapes inside a 44-pixel box and the wrench
// stopped reading at that size. A bigger box keeps one mark at every size instead of
// a simplified one at the tile, and it costs height, not width: the label keeps the
// 18 pixels it had and the column stays 124 wide.
constexpr int kTileHeight = 86;
constexpr int kTileBox = 64;
constexpr int kGlyphSize = 24;

struct TileSpec
{
    const char *label;
    Glyph glyph;
    // The six tiles are shortcuts, so they carry a command rather than a
    // .desktop id: "sakhr-terminal" is whatever terminal the session ships.
    const char *command;
};

const TileSpec kTiles[] = {
    {"الملفات", Glyph::Files, "sakhr-filemanager"},
    {"المتصفح", Glyph::Browser, "firefox"},
    {"الطرفية", Glyph::Terminal, "sakhr-terminal"},
    {"الإعدادات", Glyph::Settings, "sakhr-settings"},
    {"المتجر", Glyph::Store, "sakhr-store"},
    {"سلة المحذوفات", Glyph::Trash, "sakhr-trash"},
};

} // namespace

IconTile::IconTile(const QString &label, Glyph glyph, const QString &command,
                   QWidget *parent)
    : QWidget(parent)
    , m_label(label)
    , m_command(command)
    , m_glyph(glyph)
{
    setFixedSize(kTileWidth, kTileHeight);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setToolTip(label);
}

void IconTile::setSelected(bool selected)
{
    if (m_selected == selected)
        return;
    m_selected = selected;
    update();
}

void IconTile::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF tile((kTileWidth - kTileBox) / 2.0, 0, kTileBox, kTileBox);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_selected ? theme::tileSelectedBg()
                                : (m_hover ? theme::tileHoverBg() : theme::tileBg()));
    painter.drawRoundedRect(tile, 8, 8);
    // A hairline keeps the tile's edge visible where the wallpaper is black.
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(theme::tileBorder(), 1));
    painter.drawRoundedRect(tile.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);

    paintGlyph(painter, m_glyph,
               QRectF(tile.center().x() - kGlyphSize / 2.0, tile.center().y() - kGlyphSize / 2.0,
                      kGlyphSize, kGlyphSize),
               theme::tileIcon());

    painter.setPen(QPen(theme::tileLabel()));
    painter.setFont(theme::arabicFont(11));
    painter.drawText(QRectF(0, kTileBox + 4, kTileWidth, kTileHeight - kTileBox - 4),
                     Qt::AlignHCenter | Qt::AlignTop, m_label);
}

void IconTile::enterEvent(QEnterEvent *)
{
    m_hover = true;
    update();
}

void IconTile::leaveEvent(QEvent *)
{
    m_hover = false;
    update();
}

void IconTile::mouseReleaseEvent(QMouseEvent *event)
{
    if (!rect().contains(event->pos()))
        return;
    emit activated();
}

QString IconColumn::describeTiles() const
{
    QStringList parts;
    for (IconTile *tile : m_tiles) {
        const QRect rect = tile->geometry();
        parts.append(QStringLiteral("tile-%1=%2,%3,%4,%5")
                         .arg(tile->command())
                         .arg(rect.x())
                         .arg(rect.y())
                         .arg(rect.width())
                         .arg(rect.height()));
    }
    return parts.join(QLatin1Char(' '));
}

IconColumn::IconColumn(QWidget *parent)
    : QWidget(parent)
{
    setLayoutDirection(Qt::RightToLeft);
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8); // tile-gap

    for (const TileSpec &spec : kTiles) {
        auto *tile = new IconTile(QString::fromUtf8(spec.label), spec.glyph,
                                  QString::fromUtf8(spec.command), this);
        connect(tile, &IconTile::activated, this, [this, tile]() {
            for (IconTile *other : m_tiles)
                other->setSelected(other == tile);
            emit iconActivated(tile->label(), tile->command());
        });
        column->addWidget(tile);
        m_tiles.append(tile);
    }
    column->addStretch(1);
}

} // namespace sakhr
