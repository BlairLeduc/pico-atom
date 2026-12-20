/* tz.c — POSIX TZ strings (tz.h, design.md §11.1). */

#include "tz.h"

#include <string.h>

#include "calendar.h"

static bool digit(char c) {
    return c >= '0' && c <= '9';
}

static bool number(const char **s, int lo, int hi, int *v) {
    if (!digit(**s)) return false;
    int n = 0;
    while (digit(**s)) {
        n = n * 10 + (*(*s)++ - '0');
        if (n > hi) return false;
    }
    *v = n;
    return n >= lo;
}

/* A zone's name: three or more letters, or three or more of anything in
 * <...>. */
static bool zone_name(const char **s) {
    const char *p = *s;
    int n = 0;
    if (*p == '<') {
        for (p++; *p && *p != '>'; p++) n++;
        if (*p++ != '>') return false;
    } else {
        for (; (*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z'); p++) n++;
    }
    *s = p;
    return n >= 3;
}

/* [+-]hh[:mm[:ss]], up to `hours`. */
static bool hms(const char **s, int hours, int32_t *secs) {
    int sign = 1, h, m = 0, sec = 0;
    if (**s == '+' || **s == '-') sign = *(*s)++ == '-' ? -1 : 1;
    if (!number(s, 0, hours, &h)) return false;
    if (**s == ':') {
        (*s)++;
        if (!number(s, 0, 59, &m)) return false;
        if (**s == ':') {
            (*s)++;
            if (!number(s, 0, 59, &sec)) return false;
        }
    }
    *secs = sign * ((int32_t)h * 3600 + m * 60 + sec);
    return true;
}

static bool take(const char **s, char c) {
    if (**s != c) return false;
    (*s)++;
    return true;
}

static bool rule(const char **s, tz_rule_t *r) {
    r->time = 7200;
    if (take(s, 'J')) {
        r->kind = 'J';
        if (!number(s, 1, 365, &r->a)) return false;
    } else if (take(s, 'M')) {
        r->kind = 'M';
        if (!number(s, 1, 12, &r->a) || !take(s, '.') || !number(s, 1, 5, &r->b) ||
            !take(s, '.') || !number(s, 0, 6, &r->c)) {
            return false;
        }
    } else {
        r->kind = 'N';
        if (!number(s, 0, 365, &r->a)) return false;
    }
    return take(s, '/') ? hms(s, 167, &r->time) : true;
}

bool tz_parse(const char *s, tz_t *out) {
    tz_t z;
    memset(&z, 0, sizeof z);
    if (!zone_name(&s) || !hms(&s, 24, &z.std_west)) return false;
    if (*s) {
        if (!zone_name(&s)) return false;
        z.has_dst = true;
        z.dst_west = z.std_west - 3600;
        if (*s && *s != ',' && !hms(&s, 24, &z.dst_west)) return false;
        if (!*s) s = ",M3.2.0,M11.1.0";
        if (!take(&s, ',') || !rule(&s, &z.start) || !take(&s, ',') || !rule(&s, &z.end) || *s)
            return false;
    }
    *out = z;
    return true;
}

/* When a rule falls in a year, in local seconds. */
static int64_t rule_at(int year, const tz_rule_t *r) {
    int64_t day = calendar_days(year, 1, 1);
    if (r->kind == 'J') {
        day += r->a - 1 + (calendar_leap(year) && r->a >= 60);
    } else if (r->kind == 'N') {
        day += r->a;
    } else {
        day = calendar_days(year, r->a, 1);
        int wd = (int)((day % 7 + 11) % 7);   /* 1970-01-01 was a Thursday */
        int mday = 1 + (r->c - wd + 7) % 7 + (r->b - 1) * 7;
        if (mday > calendar_month_days(year, r->a)) mday -= 7;
        day += mday - 1;
    }
    return day * 86400 + r->time;
}

int64_t tz_local(const tz_t *z, int64_t t) {
    if (!z->has_dst) return t - z->std_west;
    int year, mon, mday;
    calendar_civil(calendar_day_of(t - z->std_west), &year, &mon, &mday);
    int64_t start = rule_at(year, &z->start) + z->std_west;
    int64_t end = rule_at(year, &z->end) + z->dst_west;
    bool dst = start < end ? t >= start && t < end : t >= start || t < end;
    return t - (dst ? z->dst_west : z->std_west);
}
