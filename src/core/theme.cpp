#include "core/theme.h"

#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStringList>
#include <QWidget>

namespace sakhr::theme {
namespace {

QColor color(int r, int g, int b, int a = 255)
{
    return QColor(r, g, b, a);
}

} // namespace

QColor background()
{
    return color(23, 24, 26);
}

QColor withTransparency(const QColor &solid, int transparencyPercent)
{
    QColor out = solid;
    const int clamped = qBound(0, transparencyPercent, 100);
    // 100% stays readable: the panel never goes below a quarter opaque.
    const int alpha = 255 - (clamped * 3) / 4;
    out.setAlpha(alpha);
    return out;
}

QColor panelSurface(int transparencyPercent)
{
    return withTransparency(color(25, 26, 28), transparencyPercent);
}

QColor menuSurface(int transparencyPercent)
{
    return withTransparency(color(30, 31, 33), transparencyPercent);
}

QColor tile()
{
    return color(37, 39, 42);
}

QColor tileHover()
{
    return color(45, 48, 52);
}

QColor tileSelected()
{
    return color(48, 52, 57);
}

QColor text()
{
    return color(230, 230, 230);
}

QColor textMuted()
{
    return color(154, 160, 166);
}

QColor line()
{
    return color(52, 56, 61);
}

QFont arabicFont(int pixelSize, int weight)
{
    QFont font;
    font.setFamilies(QStringList{QStringLiteral("Noto Sans Arabic"),
                                 QStringLiteral("Noto Naskh Arabic"),
                                 QStringLiteral("DejaVu Sans")});
    font.setPixelSize(pixelSize);
    font.setWeight(static_cast<QFont::Weight>(weight));
    return font;
}

void applyApplicationDefaults(QApplication &app)
{
    app.setLayoutDirection(Qt::RightToLeft);
    app.setFont(arabicFont(14));

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, background());
    palette.setColor(QPalette::WindowText, text());
    palette.setColor(QPalette::Base, menuSurface(0));
    palette.setColor(QPalette::Text, text());
    palette.setColor(QPalette::Button, tile());
    palette.setColor(QPalette::ButtonText, text());
    palette.setColor(QPalette::Highlight, tileSelected());
    palette.setColor(QPalette::HighlightedText, text());
    app.setPalette(palette);
}

void applyLayoutDirection(QWidget *widget)
{
    if (widget)
        widget->setLayoutDirection(Qt::RightToLeft);
}

} // namespace sakhr::theme
