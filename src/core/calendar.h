/* calendar.h — the civil calendar, for the files' stamps (design.md
 * §11.1): fattime.c, ds3231.c and tz.c. Days are counted from
 * 1970-01-01, in the proleptic Gregorian calendar; months are 1-12.
 */
#ifndef PICO_ATOM_CALENDAR_H
#define PICO_ATOM_CALENDAR_H

#include <stdbool.h>
#include <stdint.h>

bool calendar_leap(int year);
int  calendar_month_days(int year, int mon);

int64_t calendar_days(int year, int mon, int mday);
void    calendar_civil(int64_t days, int *year, int *mon, int *mday);

/* The day `s` seconds from 1970 falls in, before it too. */
int64_t calendar_day_of(int64_t s);

#endif
