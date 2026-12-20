/* tz.h — a time zone as a POSIX TZ string, the settings file's
 * `timezone` (design.md §11.1, §11.7).
 *
 * The strings the PicoCalc shell's TZ takes, read as its clock.c reads
 * them, from which the parser comes: a standard zone's name and its
 * offset WEST of UTC, then optionally a daylight-saving zone, its offset
 * (an hour less by default) and the rules for when it starts and ends
 * (,M3.2.0,M11.1.0, the United States', by default). EST5EDT;
 * GMT0BST,M3.5.0/1,M10.5.0; <+0530>-5:30.
 */
#ifndef PICO_ATOM_TZ_H
#define PICO_ATOM_TZ_H

#include <stdbool.h>
#include <stdint.h>

/* When daylight saving starts or ends: Jn (1-365, no 29 February), n
 * (0-365) or Mm.w.d (day d of week w of month m, week 5 the last), at
 * `time` seconds of local time. */
typedef struct {
    char    kind;        /* 'J', 'N' or 'M' */
    int     a, b, c;
    int32_t time;
} tz_rule_t;

/* All zero is UTC. The zones' names are not kept. */
typedef struct {
    int32_t   std_west, dst_west;   /* seconds to add to local time for UTC */
    bool      has_dst;
    tz_rule_t start, end;
} tz_t;

/* False, with *z left alone, if the string cannot be read. */
bool tz_parse(const char *s, tz_t *z);

/* Local time for a time in UTC, both in seconds since 1970. */
int64_t tz_local(const tz_t *z, int64_t utc_s);

#endif
