#pragma once

#include <QString>
#include <QWidget>

namespace sakhr {

// The question before something that cannot be undone. A desktop that powers
// off because a click landed on the wrong pixel is worse than one that asks, and
// the answer is a button, not a timer: this one never dismisses itself.
class Confirm : public QWidget
{
    Q_OBJECT

public:
    explicit Confirm(QWidget *parent = nullptr);

    // Puts one question on the screen. Escape, or the second button, cancels.
    void ask(const QString &title, const QString &body);

signals:
    void confirmed();
    void cancelled();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QRectF confirmRect() const;
    QRectF cancelRect() const;

    QString m_title;
    QString m_body;
};

} // namespace sakhr
