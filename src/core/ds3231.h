/* ds3231.h — a DS3231 real-time clock's registers as a time (design.md
 * §11.1). The port reads the chip (rtc.c); the decoding is here, without
 * the SDK, so it is checked on the host.
 */
#ifndef PICO_ATOM_DS3231_H
#define PICO_ATOM_DS3231_H

#include <stdbool.h>
#include <stdint.h>

/* Registers 0x00-0x0F, from Maxim's data sheet (19-5170): 0x00-0x06 the
 * seconds, minutes, hours, day of the week, date, month (bit 7 the
 * century) and year, in BCD; 0x0F the status, whose bit 7, OSF, says the
 * oscillator stopped and the time is lost. */
#define DS3231_REGS 16u

/* Seconds since 1970-01-01 00:00 in whatever zone the chip holds, which
 * is UTC as the PicoCalc shell writes it. False, with *s left alone, if
 * OSF is set or the registers are not a date and time. */
bool ds3231_decode(const uint8_t r[DS3231_REGS], int64_t *s);

#endif
