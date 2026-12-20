/* fattime.c — a file's timestamp, as FatFs packs it (design.md §11.1). */

#include "fattime.h"

#include "calendar.h"

uint32_t fattime_pack(int64_t local_s) {
    /* 1980-01-01 00:00 and 2107-12-31 23:59:58. */
    if (local_s < 315532800) return FATTIME_PACK(1980, 1, 1, 0, 0, 0);
    if (local_s > 4354819198) return FATTIME_PACK(2107, 12, 31, 23, 59, 58);

    unsigned sec = (unsigned)(local_s % 86400);
    int y, m, d;
    calendar_civil(calendar_day_of(local_s), &y, &m, &d);
    return FATTIME_PACK(y, m, d, sec / 3600, sec / 60 % 60, sec % 60);
}
