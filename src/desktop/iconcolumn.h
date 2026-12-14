#pragma once

#include <QString>
#include <QVector>
#include <QWidget>

#include "core/glyphs.h"

namespace sakhr {

// One desktop icon: a rounded tile, the mark, and the Arabic label under it.
class IconTile : public QWidget
{
    Q_OBJECT

public:
    IconTile(const QString &label, Glyph glyph, const QString &command,
             QWidget *parent = nullptr);

    QString label() const { return m_label; }
    // What the tile starts: a .desktop id, or a command line.
    QString command() const { return m_command; }
    void setSelected(bool selected);

signals:
    void activated();

protected:
    void paintEvent(QPaintEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QString m_label;
    QString m_command;
    Glyph m_glyph;
    bool m_selected = false;
    bool m_hover = false;
};

// The column of icons on the right edge of the desktop.
class IconColumn : public QWidget
{
    Q_OBJECT

public:
    explicit IconColumn(QWidget *parent = nullptr);

    // Where each tile is, as `tile-<command>=x,y,w,h` in this widget's
    // coordinates, joined by spaces. The walk asks the running shell for it and
    // clicks the middle of a tile instead of a remembered pixel: a coordinate
    // typed from memory is how the store window got opened by a click that
    // landed on the desktop.
    QString describeTiles() const;

signals:
    // The label is what the user reads; the command is what gets started.
    void iconActivated(const QString &label, const QString &command);

private:
    QVector<IconTile *> m_tiles;
};

} // namespace sakhr
