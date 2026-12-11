#include "core/hijricalendar.h"

namespace sakhr {
namespace {

// Umm al-Qura, published by the King Abdulaziz City for Science and Technology.
// kUmmAlQuraStart holds the Julian day number of 1 Muharram for each year from
// 1400 AH, with the start of 1500 AH closing the last year. kUmmAlQuraMonths
// holds that year's month lengths: bit i set means month i+1 has 30 days, clear
// means 29. The data is the calendar itself, not a calculation of ours.
constexpr int kFirstYear = 1400;
constexpr int kYearCount = 100;

static const qint64 kUmmAlQuraStart[] = {
    2444198, 2444553, 2444906, 2445261, 2445615, 2445970, 2446324, 2446679, 2447033, 2447387,
    2447741, 2448096, 2448450, 2448805, 2449160, 2449514, 2449868, 2450222, 2450576, 2450931,
    2451286, 2451641, 2451995, 2452349, 2452703, 2453057, 2453412, 2453767, 2454121, 2454476,
    2454830, 2455184, 2455538, 2455892, 2456247, 2456601, 2456956, 2457310, 2457664, 2458018,
    2458373, 2458727, 2459082, 2459436, 2459791, 2460145, 2460499, 2460853, 2461208, 2461563,
    2461917, 2462271, 2462625, 2462980, 2463334, 2463689, 2464043, 2464398, 2464752, 2465106,
    2465460, 2465815, 2466169, 2466524, 2466878, 2467233, 2467587, 2467941, 2468295, 2468650,
    2469004, 2469359, 2469713, 2470067, 2470421, 2470776, 2471130, 2471485, 2471839, 2472194,
    2472548, 2472902, 2473256, 2473611, 2473965, 2474320, 2474675, 2475029, 2475383, 2475737,
    2476091, 2476446, 2476801, 2477155, 2477509, 2477863, 2478217, 2478572, 2478926, 2479281,
    2479635,
};

static const quint16 kUmmAlQuraMonths[] = {
    3403, 1322, 2647, 1198, 2422, 1388, 2901, 2730, 2645, 1197,
    2397, 730, 1497, 3506, 2980, 2890, 2645, 693, 1397, 2922,
    3026, 3012, 2953, 2709, 1325, 1453, 2922, 1748, 3529, 3474,
    2726, 2390, 686, 1389, 874, 2901, 2730, 2381, 1181, 2397,
    698, 1461, 1450, 3413, 2714, 2350, 622, 1373, 2778, 1748,
    1701, 1355, 2711, 1358, 2734, 1452, 2985, 3474, 2853, 1611,
    3243, 1370, 2901, 1746, 3749, 3658, 2709, 1325, 2733, 876,
    1881, 1746, 1685, 1325, 2651, 1210, 2490, 948, 2921, 2898,
    2726, 1206, 2413, 748, 1753, 3762, 3412, 3370, 2646, 1198,
    2413, 3434, 2900, 2857, 2707, 1323, 2647, 1334, 2741, 1706,
};

const char *const kMonthNames[12] = {
    "محرم", "صفر", "ربيع الأول", "ربيع الآخر", "جمادى الأولى", "جمادى الآخرة",
    "رجب", "شعبان", "رمضان", "شوال", "ذو القعدة", "ذو الحجة",
};

} // namespace

HijriDate hijriDate(const QDate &date)
{
    HijriDate result;
    if (!date.isValid())
        return result;

    const qint64 julian = date.toJulianDay();
    if (julian < kUmmAlQuraStart[0] || julian >= kUmmAlQuraStart[kYearCount])
        return result; // outside the tables: no date rather than a wrong one

    int index = 0;
    for (int i = 0; i < kYearCount; ++i) {
        if (julian >= kUmmAlQuraStart[i] && julian < kUmmAlQuraStart[i + 1]) {
            index = i;
            break;
        }
    }

    qint64 remaining = julian - kUmmAlQuraStart[index];
    int month = 1;
    for (; month <= 12; ++month) {
        const int length = (kUmmAlQuraMonths[index] >> (month - 1)) & 1 ? 30 : 29;
        if (remaining < length)
            break;
        remaining -= length;
    }

    result.year = kFirstYear + index;
    result.month = month;
    result.day = int(remaining) + 1;
    result.valid = true;
    return result;
}

QString hijriMonthName(int month)
{
    if (month < 1 || month > 12)
        return QString();
    return QString::fromUtf8(kMonthNames[month - 1]);
}

QString hijriSourceId()
{
    return QStringLiteral("umm-al-qura");
}

} // namespace sakhr
