#pragma once

#include <QDate>
#include <QString>

namespace sakhr {

// The Hijri date the shell shows, from the Umm al-Qura tables themselves.
//
// The platform's ICU carries islamic-umalqura only sometimes: the musl build
// image does not have it at all, and a fallback to the arithmetic calendar
// silently moves every date by a day or two. For an Arabic distro a wrong Hijri
// date is worse than an absent one, so the tables are carried here as data
// (1400-1499 AH, from the published Umm al-Qura calendar) and the arithmetic
// calendar is not used at all.
struct HijriDate
{
    int year = 0;
    int month = 0;
    int day = 0;
    bool valid = false;
};

HijriDate hijriDate(const QDate &date);

// The month's name in Arabic, as the tables and every printed calendar write it.
QString hijriMonthName(int month);

// What the date came from, for the state query and for the build's check.
QString hijriSourceId();

} // namespace sakhr
