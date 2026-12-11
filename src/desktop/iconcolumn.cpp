#include "desktop/iconcolumn.h"

#include <QEnterEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kTileWidth = 58;
// Tall enough for the Arabic descenders (الموسيقى, المتجر) under the label.
constexpr int kTileHeight = 84;
constexpr int kGlyphInset = 13;

struct TileSpec
{
    const char *label;
    Glyph glyph;
};

const TileSpec kTiles[] = {
    {"الملفات", Glyph::Files},
    {"المتصفح", Glyph::Browser},
    {"الموسيقى", Glyph::Music},
    {"الطرفية", Glyph::Terminal},
    {"الإعدادات", Glyph::Settings},
    {"المتجر", Glyph::Store},
};

} // namespace

IconTile::IconTile(const QString &label, Glyph glyph, QWidget *parent)
    : QWidget(parent)
    , m_label(label)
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

    const QRectF tile(2, 2, kTileWidth - 4, kTileWidth - 4);
    if (m_selected) {
        painter.setPen(QPen(QColor(88, 94, 101), 1));
        painter.setBrush(theme::tileSelected());
    } else if (m_hover) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::tileHover());
    } else {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(31, 33, 36));
    }
    painter.drawRoundedRect(tile, 12, 12);

    paintGlyph(painter,
               m_glyph,
               QRectF(tile.x() + kGlyphInset, tile.y() + kGlyphInset,
                      tile.width() - 2 * kGlyphInset, tile.height() - 2 * kGlyphInset),
               m_selected ? theme::text() : QColor(214, 217, 220));

    painter.setPen(QPen(m_selected ? theme::text() : theme::textMuted()));
    painter.setFont(theme::arabicFont(11));
    painter.drawText(QRectF(0, kTileWidth + 4, kTileWidth, kTileHeight - kTileWidth - 4),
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

IconColumn::IconColumn(QWidget *parent)
    : QWidget(parent)
{
    setLayoutDirection(Qt::RightToLeft);
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(4);

    for (const TileSpec &spec : kTiles) {
        auto *tile = new IconTile(QString::fromUtf8(spec.label), spec.glyph, this);
        connect(tile, &IconTile::activated, this, [this, tile]() {
            for (IconTile *other : m_tiles)
                other->setSelected(other == tile);
            emit iconActivated(tile->label());
        });
        column->addWidget(tile);
        m_tiles.append(tile);
    }
    column->addStretch(1);
}

} // namespace sakhr
