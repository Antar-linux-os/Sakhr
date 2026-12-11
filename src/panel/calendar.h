#pragma once

#include <QDate>
#include <QLocale>
#include <QRectF>
#include <QString>
#include <QWidget>

namespace sakhr {

// The month calendar behind the clock: the month, its days, today marked, and
// two arrows to walk through the months. It is drawn, not built from widgets,
// so it keeps the panel's greys and needs no toolkit theme.
class CalendarPopup : public QWidget
{
    Q_OBJECT

public:
    explicit CalendarPopup(QWidget *parent = nullptr);

    void popUp(const QRect &panelGeometry, bool animated = true);
    void setCaptureMode(bool on);

    // For the shell's state query: the month on screen.
    QString describe() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    QRectF previousRect() const;
    QRectF nextRect() const;
    void stepMonth(int months);

    QDate m_shown; // the first of the month on screen
    QLocale m_locale;
};

} // namespace sakhr
