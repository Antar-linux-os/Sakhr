#pragma once

#include <QString>
#include <QWidget>

class QTimer;

namespace sakhr {

// The shell's one way of saying something out loud. Anything that fails, or is
// not built yet, appears here on the screen instead of going quietly into the
// log: a click that does nothing and a click that explains itself are different
// products.
class Notice : public QWidget
{
    Q_OBJECT

public:
    explicit Notice(QWidget *parent = nullptr);

    // Puts one message on the screen, centred, replacing whatever it was saying.
    void present(const QString &title, const QString &body, bool animated = true);

    // What it is saying right now, so a walk can assert that a key which cannot do
    // its job said why instead of failing in silence. Empty when nothing is shown.
    QString title() const { return isVisible() ? m_title : QString(); }

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void layoutForText();

    QString m_title;
    QString m_body;
    QTimer *m_dismiss = nullptr;
};

} // namespace sakhr
