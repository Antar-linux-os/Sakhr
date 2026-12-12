#include "arabiccount.h"

namespace sakhr::arabic {

QString digits(int number, bool arabicIndic)
{
    QString text = QString::number(number);
    if (!arabicIndic)
        return text;
    // ٠١٢٣٤٥٦٧٨٩, in that order: the ten Arabic-Indic digits, U+0660 to U+0669.
    static const QChar arabicIndicDigits[] = {
        QChar(0x0660), QChar(0x0661), QChar(0x0662), QChar(0x0663), QChar(0x0664),
        QChar(0x0665), QChar(0x0666), QChar(0x0667), QChar(0x0668), QChar(0x0669),
    };
    for (int i = 0; i < text.size(); ++i) {
        const QChar digit = text.at(i);
        if (digit >= QLatin1Char('0') && digit <= QLatin1Char('9'))
            text[i] = arabicIndicDigits[digit.unicode() - '0'];
    }
    return text;
}

QString counted(int number, const Counted &forms, bool arabicIndic)
{
    if (number <= 0)
        return QStringLiteral("لا ") + forms.few;
    if (number == 1)
        return forms.one;
    if (number == 2)
        return forms.two;

    const QString numeral = digits(number, arabicIndic);
    // 3 to 10 take the broken plural, 11 to 99 the accusative singular, and from
    // 100 up the plain singular. Ten itself belongs to the first group: «10 برامج».
    if (number <= 10)
        return numeral + QLatin1Char(' ') + forms.few;
    if (number <= 99)
        return numeral + QLatin1Char(' ') + forms.many;
    return numeral + QLatin1Char(' ') + forms.single;
}

} // namespace sakhr::arabic
