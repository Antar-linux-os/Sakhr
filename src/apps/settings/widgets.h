#pragma once

#include <QWidget>

// The two controls the concept draws and Qt does not draw for us: the 42x22
// switch and the rail with the knob at the end and three words under it. Both
// are painted from the tokens and both are plain widgets, so the pages that use
// them stay layouts and labels.
namespace sakhr::settings {

class ToggleSwitch : public QWidget
{
    Q_OBJECT
public:
    explicit ToggleSwitch(QWidget *parent = nullptr);

    bool isOn() const { return on_; }
    void setOn(bool on);

Q_SIGNALS:
    void toggled(bool on);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    QSize sizeHint() const override;

private:
    bool on_ = false;
};

// The rail runs right to left: 0 (بدون) at the right end, 100 (عالية) at the
// left, as the token file's layout direction says.
class TokenSlider : public QWidget
{
    Q_OBJECT
public:
    explicit TokenSlider(QWidget *parent = nullptr);

    int value() const { return value_; }
    void setValue(int value);

Q_SIGNALS:
    void valueChanged(int value);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    QSize sizeHint() const override;

private:
    void setFromPosition(int x);

    int value_ = 0;
};

} // namespace sakhr::settings
