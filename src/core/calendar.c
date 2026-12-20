/* calendar.c — the civil calendar (calendar.h, design.md §11.1). */

#include "calendar.h"

bool calendar_leap(int y) {
    return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

int calendar_month_days(int year, int mon) {
    static const uint8_t len[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    return len[mon - 1] + (mon == 2 && calendar_leap(year));
}

/* Howard Hinnant's days_from_civil and civil_from_days, in eras of 400
 * years from 0000-03-01. */
int64_t calendar_days(int year, int mon, int mday) {
    int64_t y = year - (mon <= 2);
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    int64_t yoe = y - era * 400;
    int64_t doy = (153 * (mon + (mon > 2 ? -3 : 9)) + 2) / 5 + mday - 1;
    int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void calendar_civil(int64_t days, int *year, int *mon, int *mday) {
    days += 719468;
    int64_t era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *mday = (int)(doy - (153 * mp + 2) / 5 + 1);
    *mon = (int)(mp < 10 ? mp + 3 : mp - 9);
    *year = (int)(yoe + era * 400) + (*mon <= 2);
}

int64_t calendar_day_of(int64_t s) {
    return s >= 0 ? s / 86400 : -((86399 - s) / 86400);
}
