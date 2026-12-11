#pragma once

#include <QDate>
#include <QLocale>
#include <QRectF>
#include <QString>
#include <QWidget>

namespace sakhr {

// The month calendar behind the clock: the month, its days, today marked, the
// Hijri month beside the Gregorian one, and two arrows to walk through the
// months. Clicking a day selects it and prints its full date underneath; the
// arrows and Enter do the same from the keyboard, Escape closes.
class CalendarPopup : public QWidget
{
    Q_OBJECT

public:
    explicit CalendarPopup(QWidget *parent = nullptr);

    void popUp(const QRect &panelGeometry, bool animated = true);
    void setCaptureMode(bool on);

    // For the shell's state query: the month on screen and the selected day.
    QString describe() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    QRectF previousRect() const;
    QRectF nextRect() const;
    QRectF dayRect(const QDate &date) const;
    void stepMonth(int months);
    void select(const QDate &date);
    QString hijriText(const QDate &date) const;
    QString fullDateText() const;

    QDate m_shown;    // the first of the month on screen
    QDate m_selected; // the day wearing the marker
    QLocale m_locale;
};

} // namespace sakhr
