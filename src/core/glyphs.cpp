#include "core/glyphs.h"

#include <QPainter>
#include <QIcon>
#include <QPainterPath>
#include <QPixmap>
#include <QPen>

#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
}

namespace sakhr {
namespace {

void drawFiles(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.08, y + h * 0.78);
    path.lineTo(x + w * 0.08, y + h * 0.26);
    path.lineTo(x + w * 0.42, y + h * 0.26);
    path.lineTo(x + w * 0.52, y + h * 0.40);
    path.lineTo(x + w * 0.92, y + h * 0.40);
    path.lineTo(x + w * 0.92, y + h * 0.78);
    path.closeSubpath();
    p.drawPath(path);
}

void drawBrowser(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawEllipse(QRectF(x + w * 0.12, y + h * 0.12, w * 0.76, h * 0.76));
    p.drawLine(QPointF(x + w * 0.12, y + h * 0.5), QPointF(x + w * 0.88, y + h * 0.5));
    p.drawEllipse(QRectF(x + w * 0.34, y + h * 0.12, w * 0.32, h * 0.76));
}

void drawMusic(QPainter &p, qreal x, qreal y, qreal w, qreal h, const QColor &color)
{
    p.drawLine(QPointF(x + w * 0.68, y + h * 0.18), QPointF(x + w * 0.68, y + h * 0.66));
    p.drawLine(QPointF(x + w * 0.68, y + h * 0.18), QPointF(x + w * 0.86, y + h * 0.14));
    p.drawLine(QPointF(x + w * 0.86, y + h * 0.14), QPointF(x + w * 0.86, y + h * 0.60));
    p.setBrush(color);
    p.drawEllipse(QRectF(x + w * 0.52, y + h * 0.60, w * 0.18, h * 0.16));
    p.drawEllipse(QRectF(x + w * 0.70, y + h * 0.54, w * 0.18, h * 0.16));
}

void drawTerminal(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.08, y + h * 0.16, w * 0.84, h * 0.68), w * 0.10, w * 0.10);
    p.drawLine(QPointF(x + w * 0.26, y + h * 0.40), QPointF(x + w * 0.40, y + h * 0.52));
    p.drawLine(QPointF(x + w * 0.40, y + h * 0.52), QPointF(x + w * 0.26, y + h * 0.64));
    p.drawLine(QPointF(x + w * 0.48, y + h * 0.64), QPointF(x + w * 0.70, y + h * 0.64));
}

void drawSettings(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    // The mark he sent: a gear, a circle inside it, and a wrench lying across that
    // circle with its open jaw to the upper right. Drawn in the tile pen, so the
    // ring, the inner circle and the wrench are one weight.
    //
    // It is a lot of drawing for the box a desktop tile gives it: the tile box is
    // 44 pixels, the inner circle is 22 across, and the wrench inside it is about
    // 16. At that size the wrench stops being a wrench. The geometry is written as
    // fractions of the box so it holds at any size, and the CI frames are where it
    // is judged - this is not the place to quietly simplify it.
    const qreal cx = x + w * 0.5;
    const qreal cy = y + h * 0.5;
    p.drawEllipse(QPointF(cx, cy), w * 0.35, h * 0.35);
    QPen tooth = p.pen();
    tooth.setWidthF(qMax(2.0, w * 0.10));
    p.save();
    p.setPen(tooth);
    for (int angle = 0; angle < 360; angle += 45) {
        const qreal rad = angle * kPi / 180.0;
        p.drawLine(QPointF(cx + std::cos(rad) * w * 0.37, cy + std::sin(rad) * h * 0.37),
                   QPointF(cx + std::cos(rad) * w * 0.48, cy + std::sin(rad) * h * 0.48));
    }
    p.restore();
    p.drawEllipse(QPointF(cx, cy), w * 0.25, h * 0.25);
    // The wrench: an open jaw and its handle. The jaw is an arc left open at the
    // upper right, which is what makes it a spanner rather than a ring.
    QPen wrench = p.pen();
    wrench.setWidthF(qMax(2.2, w * 0.105));
    wrench.setCapStyle(Qt::RoundCap);
    p.save();
    p.setPen(wrench);
    const qreal jx = cx + w * 0.055;
    const qreal jy = cy - h * 0.055;
    const qreal jr = w * 0.145;
    p.drawArc(QRectF(jx - jr, jy - jr, jr * 2, jr * 2), 20 * 16, 270 * 16);
    p.drawLine(QPointF(cx + w * 0.03, cy - h * 0.03),
               QPointF(cx - w * 0.20, cy + h * 0.20));
    p.restore();
}

void drawStore(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.20, y + h * 0.36);
    path.lineTo(x + w * 0.80, y + h * 0.36);
    path.lineTo(x + w * 0.74, y + h * 0.84);
    path.lineTo(x + w * 0.26, y + h * 0.84);
    path.closeSubpath();
    p.drawPath(path);
    p.drawArc(QRectF(x + w * 0.34, y + h * 0.18, w * 0.32, h * 0.30), 0, 180 * 16);
}

void drawGrid(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    for (qreal cx : {0.16, 0.56}) {
        for (qreal cy : {0.16, 0.56})
            p.drawRoundedRect(QRectF(x + w * cx, y + h * cy, w * 0.28, h * 0.28), w * 0.06, w * 0.06);
    }
}

void drawClock(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawEllipse(QRectF(x + w * 0.10, y + h * 0.10, w * 0.80, h * 0.80));
    p.drawLine(QPointF(x + w * 0.5, y + h * 0.5), QPointF(x + w * 0.5, y + h * 0.26));
    p.drawLine(QPointF(x + w * 0.5, y + h * 0.5), QPointF(x + w * 0.68, y + h * 0.58));
}

void drawHash(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.38, y + h * 0.14), QPointF(x + w * 0.30, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.66, y + h * 0.14), QPointF(x + w * 0.58, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.16, y + h * 0.38), QPointF(x + w * 0.84, y + h * 0.38));
    p.drawLine(QPointF(x + w * 0.12, y + h * 0.64), QPointF(x + w * 0.80, y + h * 0.64));
}

// The palm tree: the start button, and the mark of the shell.
void drawPalm(QPainter &p, qreal x, qreal y, qreal w, qreal h, const QColor &color)
{
    const qreal cx = x + w * 0.5;
    const qreal cy = y + h * 0.5;
    p.setBrush(color);
    p.drawRoundedRect(QRectF(cx - w * 0.045, cy - h * 0.02, w * 0.09, h * 0.40), w * 0.04, w * 0.04);
    const QPointF fronds[5] = {QPointF(-0.34, -0.10), QPointF(-0.20, -0.26), QPointF(0.0, -0.32),
                               QPointF(0.20, -0.26), QPointF(0.34, -0.10)};
    p.setBrush(Qt::NoBrush);
    for (const QPointF &frond : fronds) {
        QPainterPath path;
        path.moveTo(cx, cy - h * 0.02);
        path.quadTo(cx + w * frond.x() * 0.6, cy + h * frond.y() * 0.8,
                    cx + w * frond.x(), cy + h * frond.y());
        p.drawPath(path);
    }
}

void drawWifi(QPainter &p, qreal x, qreal y, qreal w, qreal h, const QColor &color)
{
    for (qreal size : {0.30, 0.52, 0.74}) {
        p.drawArc(QRectF(x + w * 0.5 - w * size * 0.5, y + h * 0.5 - h * size * 0.5, w * size, h * size),
                  40 * 16, 100 * 16);
    }
    p.setBrush(color);
    p.drawEllipse(QRectF(x + w * 0.44, y + h * 0.68, w * 0.12, h * 0.12));
}

void drawVolume(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.14, y + h * 0.40);
    path.lineTo(x + w * 0.32, y + h * 0.40);
    path.lineTo(x + w * 0.52, y + h * 0.20);
    path.lineTo(x + w * 0.52, y + h * 0.80);
    path.lineTo(x + w * 0.32, y + h * 0.60);
    path.lineTo(x + w * 0.14, y + h * 0.60);
    path.closeSubpath();
    p.drawPath(path);
    p.drawArc(QRectF(x + w * 0.40, y + h * 0.30, w * 0.40, h * 0.40), -60 * 16, 120 * 16);
}

void drawPower(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawArc(QRectF(x + w * 0.16, y + h * 0.18, w * 0.68, h * 0.68), 60 * 16, 240 * 16);
    p.drawLine(QPointF(x + w * 0.5, y + h * 0.10), QPointF(x + w * 0.5, y + h * 0.46));
}

void drawRestart(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawArc(QRectF(x + w * 0.16, y + h * 0.16, w * 0.68, h * 0.68), 30 * 16, 280 * 16);
    QPainterPath path;
    path.moveTo(x + w * 0.80, y + h * 0.14);
    path.lineTo(x + w * 0.80, y + h * 0.36);
    path.lineTo(x + w * 0.58, y + h * 0.36);
    p.drawPath(path);
}

void drawLock(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.22, y + h * 0.44, w * 0.56, h * 0.40), w * 0.08, w * 0.08);
    p.drawArc(QRectF(x + w * 0.32, y + h * 0.14, w * 0.36, h * 0.44), 0, 180 * 16);
}

void drawSearch(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawEllipse(QRectF(x + w * 0.12, y + h * 0.12, w * 0.56, h * 0.56));
    p.drawLine(QPointF(x + w * 0.66, y + h * 0.66), QPointF(x + w * 0.90, y + h * 0.90));
}

// عام: a sun, eight rays around a small disc.
void drawSun(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    const qreal cx = x + w * 0.5;
    const qreal cy = y + h * 0.5;
    p.drawEllipse(QRectF(cx - w * 0.17, cy - h * 0.17, w * 0.34, h * 0.34));
    for (int angle = 0; angle < 360; angle += 45) {
        const qreal rad = angle * kPi / 180.0;
        p.drawLine(QPointF(cx + std::cos(rad) * w * 0.30, cy + std::sin(rad) * h * 0.30),
                   QPointF(cx + std::cos(rad) * w * 0.44, cy + std::sin(rad) * h * 0.44));
    }
}

// المظهر: a disc half filled, the usual mark for contrast.
void drawContrast(QPainter &p, qreal x, qreal y, qreal w, qreal h, const QColor &color)
{
    const QRectF disc(x + w * 0.10, y + h * 0.10, w * 0.80, h * 0.80);
    p.drawEllipse(disc);
    QPainterPath half;
    half.moveTo(disc.center().x(), disc.top());
    half.arcTo(disc, 90, -180);
    half.closeSubpath();
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawPath(half);
}

// الشاشة: a monitor on a stand.
void drawDesktop(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.08, y + h * 0.16, w * 0.84, h * 0.56), w * 0.08, w * 0.08);
    p.drawLine(QPointF(x + w * 0.50, y + h * 0.72), QPointF(x + w * 0.50, y + h * 0.84));
    p.drawLine(QPointF(x + w * 0.30, y + h * 0.86), QPointF(x + w * 0.70, y + h * 0.86));
}

// الشبكة: a globe with a meridian and the equator.
void drawGlobe(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawEllipse(QRectF(x + w * 0.10, y + h * 0.10, w * 0.80, h * 0.80));
    p.drawEllipse(QRectF(x + w * 0.32, y + h * 0.10, w * 0.36, h * 0.80));
    p.drawLine(QPointF(x + w * 0.10, y + h * 0.50), QPointF(x + w * 0.90, y + h * 0.50));
}

// الحساب: a head and shoulders.
void drawPerson(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawEllipse(QRectF(x + w * 0.32, y + h * 0.12, w * 0.36, h * 0.36));
    p.drawArc(QRectF(x + w * 0.16, y + h * 0.52, w * 0.68, h * 0.62), 0, 180 * 16);
}

// A cross, for the one place the design wants a dismiss mark.
void drawClose(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.26, y + h * 0.26), QPointF(x + w * 0.74, y + h * 0.74));
    p.drawLine(QPointF(x + w * 0.74, y + h * 0.26), QPointF(x + w * 0.26, y + h * 0.74));
}

// A line triangle with an exclamation, the warning mark: no yellow anywhere.
void drawWarning(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.50, y + h * 0.10);
    path.lineTo(x + w * 0.94, y + h * 0.86);
    path.lineTo(x + w * 0.06, y + h * 0.86);
    path.closeSubpath();
    p.drawPath(path);
    p.drawLine(QPointF(x + w * 0.50, y + h * 0.36), QPointF(x + w * 0.50, y + h * 0.60));
    p.drawPoint(QPointF(x + w * 0.50, y + h * 0.72));
}

// ---- the file manager's set -------------------------------------------------

// The folder: a tab on the top edge, rounded corners, stroke only, as the
// concept draws it in the grid at 42px.
void drawFolder(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.10, y + h * 0.80);
    path.lineTo(x + w * 0.10, y + h * 0.30);
    path.lineTo(x + w * 0.36, y + h * 0.30);
    path.lineTo(x + w * 0.44, y + h * 0.22);
    path.lineTo(x + w * 0.64, y + h * 0.22);
    path.lineTo(x + w * 0.72, y + h * 0.30);
    path.lineTo(x + w * 0.90, y + h * 0.30);
    path.lineTo(x + w * 0.90, y + h * 0.80);
    path.closeSubpath();
    p.drawPath(path);
}

// The file: a page with the corner folded over.
void drawFilePage(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    QPainterPath path;
    path.moveTo(x + w * 0.26, y + h * 0.14);
    path.lineTo(x + w * 0.60, y + h * 0.14);
    path.lineTo(x + w * 0.76, y + h * 0.32);
    path.lineTo(x + w * 0.76, y + h * 0.86);
    path.lineTo(x + w * 0.26, y + h * 0.86);
    path.closeSubpath();
    p.drawPath(path);
    p.drawLine(QPointF(x + w * 0.60, y + h * 0.14), QPointF(x + w * 0.60, y + h * 0.32));
    p.drawLine(QPointF(x + w * 0.60, y + h * 0.32), QPointF(x + w * 0.76, y + h * 0.32));
}

void drawHome(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.14, y + h * 0.48), QPointF(x + w * 0.50, y + h * 0.16));
    p.drawLine(QPointF(x + w * 0.50, y + h * 0.16), QPointF(x + w * 0.86, y + h * 0.48));
    p.drawLine(QPointF(x + w * 0.24, y + h * 0.46), QPointF(x + w * 0.24, y + h * 0.84));
    p.drawLine(QPointF(x + w * 0.76, y + h * 0.46), QPointF(x + w * 0.76, y + h * 0.84));
    p.drawLine(QPointF(x + w * 0.24, y + h * 0.84), QPointF(x + w * 0.76, y + h * 0.84));
}

void drawDownload(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.50, y + h * 0.14), QPointF(x + w * 0.50, y + h * 0.58));
    p.drawLine(QPointF(x + w * 0.32, y + h * 0.40), QPointF(x + w * 0.50, y + h * 0.58));
    p.drawLine(QPointF(x + w * 0.68, y + h * 0.40), QPointF(x + w * 0.50, y + h * 0.58));
    p.drawLine(QPointF(x + w * 0.20, y + h * 0.76), QPointF(x + w * 0.20, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.20, y + h * 0.86), QPointF(x + w * 0.80, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.80, y + h * 0.86), QPointF(x + w * 0.80, y + h * 0.76));
}

void drawDocuments(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.26, y + h * 0.14, w * 0.48, h * 0.72), w * 0.05, w * 0.05);
    p.drawLine(QPointF(x + w * 0.36, y + h * 0.36), QPointF(x + w * 0.64, y + h * 0.36));
    p.drawLine(QPointF(x + w * 0.36, y + h * 0.50), QPointF(x + w * 0.64, y + h * 0.50));
    p.drawLine(QPointF(x + w * 0.36, y + h * 0.64), QPointF(x + w * 0.56, y + h * 0.64));
}

void drawImage(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.12, y + h * 0.22, w * 0.76, h * 0.56), w * 0.05, w * 0.05);
    p.drawEllipse(QRectF(x + w * 0.28, y + h * 0.34, w * 0.14, h * 0.14));
    QPainterPath hill;
    hill.moveTo(x + w * 0.18, y + h * 0.72);
    hill.lineTo(x + w * 0.42, y + h * 0.50);
    hill.lineTo(x + w * 0.60, y + h * 0.66);
    hill.lineTo(x + w * 0.72, y + h * 0.56);
    hill.lineTo(x + w * 0.84, y + h * 0.72);
    p.drawPath(hill);
}

void drawVideo(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.10, y + h * 0.30, w * 0.56, h * 0.40), w * 0.05, w * 0.05);
    QPainterPath lens;
    lens.moveTo(x + w * 0.70, y + h * 0.44);
    lens.lineTo(x + w * 0.90, y + h * 0.32);
    lens.lineTo(x + w * 0.90, y + h * 0.68);
    lens.lineTo(x + w * 0.70, y + h * 0.56);
    p.drawPath(lens);
}

void drawDisk(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawRoundedRect(QRectF(x + w * 0.10, y + h * 0.28, w * 0.80, h * 0.44), w * 0.07, w * 0.07);
    p.drawLine(QPointF(x + w * 0.10, y + h * 0.44), QPointF(x + w * 0.90, y + h * 0.44));
    p.drawLine(QPointF(x + w * 0.10, y + h * 0.58), QPointF(x + w * 0.90, y + h * 0.58));
}

void drawChevronLeft(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.62, y + h * 0.18), QPointF(x + w * 0.36, y + h * 0.50));
    p.drawLine(QPointF(x + w * 0.36, y + h * 0.50), QPointF(x + w * 0.62, y + h * 0.82));
}

void drawChevronRight(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    p.drawLine(QPointF(x + w * 0.38, y + h * 0.18), QPointF(x + w * 0.64, y + h * 0.50));
    p.drawLine(QPointF(x + w * 0.64, y + h * 0.50), QPointF(x + w * 0.38, y + h * 0.82));
}

void drawTrash(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    // A lid with a handle, and a tapered body with two ribs: the same stroke
    // weight as the rest, no fill, so it reads at 24px on the desktop.
    p.drawLine(QPointF(x + w * 0.14, y + h * 0.28), QPointF(x + w * 0.86, y + h * 0.28));
    p.drawLine(QPointF(x + w * 0.38, y + h * 0.18), QPointF(x + w * 0.62, y + h * 0.18));
    p.drawLine(QPointF(x + w * 0.38, y + h * 0.18), QPointF(x + w * 0.36, y + h * 0.28));
    p.drawLine(QPointF(x + w * 0.62, y + h * 0.18), QPointF(x + w * 0.64, y + h * 0.28));
    p.drawLine(QPointF(x + w * 0.22, y + h * 0.30), QPointF(x + w * 0.28, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.78, y + h * 0.30), QPointF(x + w * 0.72, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.28, y + h * 0.86), QPointF(x + w * 0.72, y + h * 0.86));
    p.drawLine(QPointF(x + w * 0.44, y + h * 0.42), QPointF(x + w * 0.46, y + h * 0.74));
    p.drawLine(QPointF(x + w * 0.56, y + h * 0.42), QPointF(x + w * 0.54, y + h * 0.74));
}

void drawMenu(QPainter &p, qreal x, qreal y, qreal w, qreal h)
{
    for (qreal fy : {0.28, 0.50, 0.72})
        p.drawLine(QPointF(x + w * 0.16, y + h * fy), QPointF(x + w * 0.84, y + h * fy));
}

} // namespace

void paintGlyph(QPainter &painter, Glyph glyph, const QRectF &rect, const QColor &color)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPen pen(color);
    pen.setWidthF(qMax(1.4, rect.width() * 0.055));
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    const qreal x = rect.x();
    const qreal y = rect.y();
    const qreal w = rect.width();
    const qreal h = rect.height();

    switch (glyph) {
    case Glyph::Files: drawFiles(painter, x, y, w, h); break;
    case Glyph::Browser: drawBrowser(painter, x, y, w, h); break;
    case Glyph::Music: drawMusic(painter, x, y, w, h, color); break;
    case Glyph::Terminal: drawTerminal(painter, x, y, w, h); break;
    case Glyph::Settings: drawSettings(painter, x, y, w, h); break;
    case Glyph::Store: drawStore(painter, x, y, w, h); break;
    case Glyph::Grid: drawGrid(painter, x, y, w, h); break;
    case Glyph::Clock: drawClock(painter, x, y, w, h); break;
    case Glyph::Hash: drawHash(painter, x, y, w, h); break;
    case Glyph::Palm: drawPalm(painter, x, y, w, h, color); break;
    case Glyph::Wifi: drawWifi(painter, x, y, w, h, color); break;
    case Glyph::Volume: drawVolume(painter, x, y, w, h); break;
    case Glyph::Power: drawPower(painter, x, y, w, h); break;
    case Glyph::Restart: drawRestart(painter, x, y, w, h); break;
    case Glyph::Lock: drawLock(painter, x, y, w, h); break;
    case Glyph::Search: drawSearch(painter, x, y, w, h); break;
    case Glyph::Sun: drawSun(painter, x, y, w, h); break;
    case Glyph::Contrast: drawContrast(painter, x, y, w, h, color); break;
    case Glyph::Desktop: drawDesktop(painter, x, y, w, h); break;
    case Glyph::Globe: drawGlobe(painter, x, y, w, h); break;
    case Glyph::Person: drawPerson(painter, x, y, w, h); break;
    case Glyph::Close: drawClose(painter, x, y, w, h); break;
    case Glyph::Warning: drawWarning(painter, x, y, w, h); break;
    case Glyph::Folder: drawFolder(painter, x, y, w, h); break;
    case Glyph::FilePage: drawFilePage(painter, x, y, w, h); break;
    case Glyph::Home: drawHome(painter, x, y, w, h); break;
    case Glyph::Download: drawDownload(painter, x, y, w, h); break;
    case Glyph::Documents: drawDocuments(painter, x, y, w, h); break;
    case Glyph::Image: drawImage(painter, x, y, w, h); break;
    case Glyph::Video: drawVideo(painter, x, y, w, h); break;
    case Glyph::Disk: drawDisk(painter, x, y, w, h); break;
    case Glyph::ChevronLeft: drawChevronLeft(painter, x, y, w, h); break;
    case Glyph::ChevronRight: drawChevronRight(painter, x, y, w, h); break;
    case Glyph::Menu: drawMenu(painter, x, y, w, h); break;
    case Glyph::Trash: drawTrash(painter, x, y, w, h); break;
    case Glyph::Dot:
        painter.setBrush(color);
        painter.drawEllipse(QRectF(x + w * 0.2, y + h * 0.2, w * 0.6, h * 0.6));
        break;
    }

    painter.restore();
}

QIcon makeGlyphIcon(Glyph glyph, int size, const QColor &color)
{
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    paintGlyph(painter, glyph, QRectF(0, 0, size, size), color);
    painter.end();
    return QIcon(pixmap);
}

} // namespace sakhr
