#pragma once

#include <QPalette>
#include <QString>
#include <QWidget>

class QApplication;
class QMessageBox;

namespace sakhr::ui {

// The palette both windows run on. The windows are the concept's light grey, so
// the whole application is light: the engine's own dialogs then come out
// readable instead of inheriting the shell's dark palette.
QPalette lightPalette();
void applyLightDefaults(QApplication &app);

// A dialog that pops over one of our windows wears the window's palette, the
// toolbar's surface for its buttons, and one grey line triangle instead of the
// stock yellow warning icon: red and yellow appear nowhere in the design.
void styleDialog(QMessageBox *box);
void setWarningGlyph(QMessageBox *box);

// The concept's title bar: 34px of light grey, three 9x9 dots at the trailing
// end (left, in RTL) and the title against the leading end. The dots are
// painted rather than built from buttons so they are exactly the concept's 9x9,
// 5 apart, and their order is the shell's own frame order: minimise, maximise,
// close from left to right (data/themes/Sakhr/openbox-3/themerc).
class TitleBar : public QWidget
{
    Q_OBJECT
public:
    explicit TitleBar(const QString &title, QWidget *parent = nullptr);

    void setTitle(const QString &title);
    QString title() const { return title_; }

Q_SIGNALS:
    void minimizeClicked();
    void maximizeClicked();
    void closeClicked();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    QRect dotRect(int index) const;
    int dotAt(const QPoint &pos) const;

    QString title_;
    QPoint dragOffset_;
    bool dragging_ = false;
};

} // namespace sakhr::ui
