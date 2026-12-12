#pragma once

#include <QString>

// Counting in Arabic. A number and the noun it counts are one phrase, and the
// noun changes shape with the number: «لا برامج», «برنامج واحد», «برنامجان»,
// «3 برامج», «11 برنامجًا», «100 برنامج». Writing «3 برنامج» is the mistake this
// exists to stop, and it is a mistake every window makes separately unless the
// rule lives in one place.
//
// One helper, one place to be wrong, and it covers counts nobody has shipped
// yet: a category of 11 packages, a search that finds 102, an empty list.
//
// Digits are separate. The person may have asked for Arabic-Indic digits, and a
// window that writes «3 برامج» while the panel writes «٣ برامج» looks broken in a
// way neither window is, so both decisions come through here.
namespace sakhr::arabic {

// 3, or ٣ when the person asked for Arabic-Indic digits.
QString digits(int number, bool arabicIndic);

// The forms a counted noun takes. برنامج is the example throughout.
struct Counted
{
    QString one;    // «برنامج واحد» — the singular plus the word for one
    QString two;    // «برنامجان»    — the dual, and no numeral in front of it
    QString few;    // «برامج»       — the broken plural, for 3 to 10
    QString many;   // «برنامجًا»     — the accusative singular, for 11 to 99
    QString single; // «برنامج»      — the plain singular, for 100 and up
};

// The phrase for `number` counted in `forms`. Zero is «لا» and the plural, one
// and two are words, and everything above two carries a numeral.
QString counted(int number, const Counted &forms, bool arabicIndic = false);

} // namespace sakhr::arabic
