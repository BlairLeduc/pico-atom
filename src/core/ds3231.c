/* ds3231.c — a DS3231's registers as a time (ds3231.h, design.md §11.1). */

#include "ds3231.h"

#include "calendar.h"

/* A BCD byte, or -1 if a digit is not one. */
static int bcd(uint8_t b) {
    if ((b & 15u) > 9u || b >> 4 > 9) return -1;
    return (b >> 4) * 10 + (b & 15);
}

bool ds3231_decode(const uint8_t r[DS3231_REGS], int64_t *s) {
    if (r[15] & 0x80u) return false;

    int sec = bcd(r[0] & 0x7Fu), min = bcd(r[1] & 0x7Fu), hour;
    if (r[2] & 0x40u) {   /* the 12-hour form: bit 5 is PM */
        hour = bcd(r[2] & 0x1Fu);
        if (hour < 1 || hour > 12) return false;
        hour = hour % 12 + ((r[2] & 0x20u) ? 12 : 0);
    } else {
        hour = bcd(r[2] & 0x3Fu);
    }
    int day = bcd(r[4] & 0x3Fu), mon = bcd(r[5] & 0x1Fu), yy = bcd(r[6]);
    if (sec < 0 || sec > 59 || min < 0 || min > 59 || hour < 0 || hour > 23) return false;
    if (yy < 0 || mon < 1 || mon > 12 || day < 1) return false;
    int year = 2000 + yy + ((r[5] & 0x80u) ? 100 : 0);
    if (day > calendar_month_days(year, mon)) return false;

    *s = calendar_days(year, mon, day) * 86400 + hour * 3600 + min * 60 + sec;
    return true;
}
