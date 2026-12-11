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
    IconTile(const QString &label, Glyph glyph, QWidget *parent = nullptr);

    QString label() const { return m_label; }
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

signals:
    void iconActivated(const QString &label);

private:
    QVector<IconTile *> m_tiles;
};

} // namespace sakhr
