/* test_ds3231.c — a DS3231's registers as a time (ds3231.h, design.md
 * §11.1), against the system's gmtime, and what is refused.
 */

#include <string.h>
#include <time.h>

#include "ds3231.h"
#include "test_util.h"

static uint8_t bcd(int n) { return (uint8_t)(n / 10 << 4 | n % 10); }

/* The registers as the chip holds `s`, in either form of the hours. */
static void regs(int64_t s, bool twelve, uint8_t r[DS3231_REGS]) {
    time_t t = (time_t)s;
    const struct tm *tm = gmtime(&t);
    memset(r, 0, DS3231_REGS);
    r[0] = bcd(tm->tm_sec);
    r[1] = bcd(tm->tm_min);
    r[2] = bcd(tm->tm_hour);
    if (twelve) {
        int h = tm->tm_hour % 12;
        r[2] = (uint8_t)(0x40 | (tm->tm_hour >= 12 ? 0x20 : 0) | bcd(h ? h : 12));
    }
    r[3] = (uint8_t)(tm->tm_wday + 1);
    r[4] = bcd(tm->tm_mday);
    r[5] = (uint8_t)(bcd(tm->tm_mon + 1) | (tm->tm_year >= 200 ? 0x80 : 0));
    r[6] = bcd(tm->tm_year % 100);
}

/* 2026-12-19 21:43:24 with one register changed is refused. */
static bool refused(unsigned reg, uint8_t value) {
    uint8_t r[DS3231_REGS];
    int64_t s = -1;
    regs(1797716604, false, r);
    r[reg] = value;
    return !ds3231_decode(r, &s) && s == -1;
}

int main(void) {
    uint8_t r[DS3231_REGS];
    int64_t s = 0;

    /* By hand: 2026-12-19 21:43:24, Saturday. */
    static const uint8_t hand[DS3231_REGS] = { 0x24, 0x43, 0x21, 0x07, 0x19, 0x12, 0x26 };
    CHECK(ds3231_decode(hand, &s) && s == 1797716604, "a date by hand");

    if (sizeof(time_t) >= 8) {
        int bad = 0;
        /* 2000-01-01 to 2199-12-31, at a time that moves through the day. */
        for (int64_t t = 946684800; t < 7258118400; t += 86400 + 3607) {
            for (int twelve = 0; twelve < 2; twelve++) {
                regs(t, twelve != 0, r);
                if (!ds3231_decode(r, &s) || s != t) bad++;
            }
        }
        CHECK(bad == 0, "2000-2199 agrees with gmtime, in 24- and 12-hour form");
    }

    CHECK(refused(15, 0x80), "OSF: the oscillator stopped");
    CHECK(refused(0, 0x60), "60 seconds");
    CHECK(refused(0, 0x1A), "a digit that is not BCD");
    CHECK(refused(1, 0x60), "60 minutes");
    CHECK(refused(2, 0x24), "24 o'clock");
    CHECK(refused(2, 0x40), "0 o'clock in 12-hour form");
    CHECK(refused(2, 0x53), "13 o'clock in 12-hour form");
    CHECK(refused(4, 0x00), "day 0");
    CHECK(refused(4, 0x32), "day 32");
    CHECK(refused(5, 0x00), "month 0");
    CHECK(refused(5, 0x13), "month 13");
    CHECK(refused(6, 0xFF), "a year that is not BCD");
    CHECK(refused(5, 0x02) == false, "19 February is a date");

    memset(r, 0xFF, sizeof r);
    CHECK(!ds3231_decode(r, &s), "a bus that reads all ones");

    regs(951782400, false, r);   /* 2000-02-29 */
    CHECK(ds3231_decode(r, &s), "2000 is a leap year");
    r[6] = 0x26;
    CHECK(!ds3231_decode(r, &s), "2026 is not");
    r[6] = 0x00;
    r[5] = 0x82;
    CHECK(!ds3231_decode(r, &s), "nor 2100");
    TEST_DONE();
}
