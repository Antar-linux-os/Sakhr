#include "desktop/iconcolumn.h"

#include <QEnterEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>

#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kTileWidth = 92;
// Tall enough for the Arabic descenders (الموسيقى, المتجر) under the label.
constexpr int kTileHeight = 66;
constexpr int kTileBox = 44;
constexpr int kGlyphSize = 24;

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

    const QRectF tile((kTileWidth - kTileBox) / 2.0, 0, kTileBox, kTileBox);
    painter.setPen(Qt::NoPen);
    painter.setBrush(m_selected ? theme::tileSelectedBg()
                                : (m_hover ? theme::rowSelected() : QColor(0, 0, 0, 0)));
    painter.drawRoundedRect(tile, 8, 8);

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

IconColumn::IconColumn(QWidget *parent)
    : QWidget(parent)
{
    setLayoutDirection(Qt::RightToLeft);
    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(8); // tile-gap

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
