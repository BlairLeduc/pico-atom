/* rtc.h — the board's time, which files on the card are stamped with
 * (design.md §11.1): get_fattime(), FatFs's clock, is in rtc.c.
 *
 * Local time, from the first of these that has it:
 *
 *   1. the PicoCalc shell's clock (picocalc_shell.h): UTC in the RP2350's
 *      always-on timer, and the local offset the shell had when it
 *      started us. Read whenever it is wanted;
 *   2. a DS3231 on i2c0 at GP4 (SDA) and GP5 (SCL), address 0x68
 *      (hardware-notes.md §1.1), which holds UTC as the shell writes it.
 *      The settings file's `timezone` makes it local, or it is stamped
 *      as UTC. Only in the build that ships: the development build has
 *      UART1 on those pins;
 *   3. neither: FATTIME_UNSET.
 *
 * None of them is ever set here. The chip is read once, at boot, and the
 * microsecond timer runs on from there: by default VIA port B has its
 * pins from then on (portb.h). Core 1 only, as all card work.
 */
#ifndef PICO_ATOM_RTC_H
#define PICO_ATOM_RTC_H

#include "tz.h"

/* Find the time, before portb_set and the first write to the card. */
void rtc_init(void);

/* The zone for the chip's time, once the settings file is read. */
void rtc_set_zone(const tz_t *z);

#endif /* PICO_ATOM_RTC_H */
