/* test_tz.c — POSIX TZ strings (tz.h, design.md §11.1), against the
 * system's localtime over the same strings.
 */

#define _POSIX_C_SOURCE 200809L   /* setenv, tzset */

#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "calendar.h"
#include "test_util.h"
#include "tz.h"

static int64_t system_local(int64_t s) {
    time_t t = (time_t)s;
    const struct tm *tm = localtime(&t);
    return calendar_days(tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday) * 86400 +
           tm->tm_hour * 3600 + tm->tm_min * 60 + tm->tm_sec;
}

int main(void) {
    tz_t z;

    /* 2000-2037, every half hour or so, with each rule's kind, both
     * hemispheres. */
    static const char *const zones[] = {
        "UTC0",
        "EST5EDT,M3.2.0,M11.1.0",
        "GMT0BST,M3.5.0/1,M10.5.0",
        "CET-1CEST,M3.5.0,M10.5.0/3",
        "AEST-10AEDT,M10.1.0,M4.1.0/3",
        "NST3:30NDT,M3.2.0,M11.1.0",
        "<+1030>-10:30<+11>-11,M10.1.0,M4.1.0",
        "<+0530>-5:30",
        "XXX3YYY,J60,J300/4",
        "XXX-3YYY,59,299",
    };
    for (size_t i = 0; i < sizeof zones / sizeof zones[0]; i++) {
        CHECK(tz_parse(zones[i], &z), "%s is read", zones[i]);
        setenv("TZ", zones[i], 1);
        tzset();
        int bad = 0;
        for (int64_t t = 946684800; t < 2145916800; t += 1801)
            if (tz_local(&z, t) != system_local(t)) bad++;
        CHECK(bad == 0, "%s: %d times differ from localtime", zones[i], bad);
    }

    /* To the second, by hand: London's clocks change at 01:00 UTC. */
    CHECK(tz_parse("GMT0BST,M3.5.0/1,M10.5.0", &z), "London");
    CHECK(tz_local(&z, 1774745999) == 1774745999, "2026-03-29 00:59:59, GMT");
    CHECK(tz_local(&z, 1774746000) == 1774746000 + 3600, "01:00:00, BST");
    CHECK(tz_local(&z, 1792889999) == 1792889999 + 3600, "2026-10-25 00:59:59 UTC, BST");
    CHECK(tz_local(&z, 1792890000) == 1792890000, "01:00:00, GMT");

    /* A rule's time before its day, which macOS's localtime refuses: Nuuk
     * changes with Europe, at 01:00 UTC, 23:00 on the Saturday there. */
    CHECK(tz_parse("<-02>2<-01>,M3.5.0/-1,M10.5.0/0", &z), "Nuuk");
    CHECK(tz_local(&z, 1774745999) == 1774745999 - 7200 &&
          tz_local(&z, 1774746000) == 1774746000 - 3600, "Nuuk in March");
    CHECK(tz_local(&z, 1792889999) == 1792889999 - 3600 &&
          tz_local(&z, 1792890000) == 1792890000 - 7200, "Nuuk in October");

    tz_t us, utc;
    memset(&utc, 0, sizeof utc);
    CHECK(tz_local(&utc, 1797716604) == 1797716604, "all zero is UTC");
    CHECK(tz_parse("EST5EDT", &z) && tz_parse("EST5EDT,M3.2.0,M11.1.0", &us) &&
          tz_local(&z, 1783000000) == 1783000000 - 4 * 3600 &&
          tz_local(&z, 1783000000) == tz_local(&us, 1783000000), "the rules by default");

    static const char *const wrong[] = {
        "", "UTC", "EST", "ES5", "5", "+01:00", "Europe/London", ":America/New_York", "EST25",
        "EST5:60", "EST5 EDT", "EST5ED", "EST5EDT,", "EST5EDT,M3.2.0", "EST5EDT,M3.2.0,",
        "EST5EDT,M13.2.0,M11.1.0", "EST5EDT,M3.6.0,M11.1.0", "EST5EDT,M3.2.7,M11.1.0",
        "EST5EDT,M3.2,M11.1.0", "EST5EDT,J0,J300", "EST5EDT,366,10", "EST5EDT,M3.2.0/,M11.1.0",
        "EST5EDT,M3.2.0,M11.1.0x", "<+01-1", "<+>-1", "EST99999999999999999999",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        memset(&z, 0x55, sizeof z);
        tz_t was = z;
        CHECK(!tz_parse(wrong[i], &z) && memcmp(&z, &was, sizeof z) == 0, "\"%s\" is refused",
              wrong[i]);
    }
    TEST_DONE();
}
