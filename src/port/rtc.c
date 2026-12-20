/* rtc.c — the board's time, for the files' stamps (rtc.h, design.md §11.1). */

#include "rtc.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "pico/stdlib.h"

#include "ff.h"
#include "picocalc_shell.h"

#include "ds3231.h"
#include "fattime.h"

#ifndef PICOCALC_SHELL_HAS_TIME
#error "the shell's clock needs hardware_powman linked"
#endif

static bool s_chip;          /* the DS3231 gave a time at boot        */
static int64_t s_chip_utc;   /* that time, in seconds from 1970       */
static uint64_t s_chip_us;   /* the microsecond timer when it did     */
static tz_t s_zone;          /* UTC until it is set                   */

#if !PICO_ATOM_UART
#include "hardware/gpio.h"
#include "hardware/i2c.h"

#define RTC_I2C        i2c0
#define RTC_PIN_SDA    4u
#define RTC_PIN_SCL    5u
#define RTC_PINS       (1u << RTC_PIN_SDA | 1u << RTC_PIN_SCL)
#define RTC_ADDR       0x68u
#define RTC_HZ         100000u
/* 17 bytes and their ACKs are 1.6 ms at 100 kHz. */
#define RTC_TIMEOUT_US 5000u

/* The chip's registers in one transfer, which it keeps consistent, and
 * the pins left as reset leaves them. */
static bool read_chip(uint8_t r[DS3231_REGS]) {
    gpio_init_mask(RTC_PINS);
    gpio_pull_up(RTC_PIN_SDA);
    gpio_pull_up(RTC_PIN_SCL);
    busy_wait_us_32(100);   /* the pull-ups' settling */

    /* The pins are the user port's too, so a circuit may be on them
     * instead (§7.4): one that holds either low is not an idle bus, and
     * is not driven. */
    bool ok = false;
    if ((gpio_get_all() & RTC_PINS) == RTC_PINS) {
        i2c_init(RTC_I2C, RTC_HZ);
        gpio_set_function(RTC_PIN_SDA, GPIO_FUNC_I2C);
        gpio_set_function(RTC_PIN_SCL, GPIO_FUNC_I2C);
        const uint8_t reg = 0;
        ok = i2c_write_timeout_us(RTC_I2C, RTC_ADDR, &reg, 1, true, RTC_TIMEOUT_US) == 1 &&
             i2c_read_timeout_us(RTC_I2C, RTC_ADDR, r, DS3231_REGS, false, RTC_TIMEOUT_US) ==
                 (int)DS3231_REGS;
        i2c_deinit(RTC_I2C);
    }
    gpio_deinit(RTC_PIN_SDA);
    gpio_deinit(RTC_PIN_SCL);
    gpio_pull_down(RTC_PIN_SDA);
    gpio_pull_down(RTC_PIN_SCL);
    return ok;
}
#endif

void rtc_init(void) {
    int64_t utc_ms;
    int offset_min;
    if (picocalc_shell_time(&utc_ms, &offset_min)) {
        printf("  clock        : the shell's, UTC%+d min\n", offset_min);
        return;
    }
#if !PICO_ATOM_UART
    uint8_t r[DS3231_REGS];
    s_chip = read_chip(r) && ds3231_decode(r, &s_chip_utc);
    s_chip_us = time_us_64();
#endif
    printf("  clock        : %s\n", s_chip ? "the DS3231's" : "not set");
}

void rtc_set_zone(const tz_t *z) {
    s_zone = *z;
}

/* FatFs's clock (ffconf.h). */
DWORD get_fattime(void) {
    int64_t utc_ms;
    int offset_min;
    if (picocalc_shell_time(&utc_ms, &offset_min))
        return fattime_pack(utc_ms / 1000 + (int64_t)offset_min * 60);
    if (s_chip) {
        int64_t utc_s = s_chip_utc + (int64_t)((time_us_64() - s_chip_us) / 1000000u);
        return fattime_pack(tz_local(&s_zone, utc_s));
    }
    return FATTIME_UNSET;
}
