#ifndef RTC_H
#define RTC_H

#include <stdbool.h>
#include <stdint.h>

/* Календарь-часы без libc: локальное время, эпоха от 1970-01-01 00:00:00. */

typedef struct {
    uint16_t year; /* 2000..2099 */
    uint8_t month; /* 1..12 */
    uint8_t day;   /* 1..31 */
    uint8_t hour;  /* 0..23 */
    uint8_t minute;
    uint8_t second;
} rtc_time_t;

bool rtc_is_leap(uint16_t year);
uint8_t rtc_days_in_month(uint16_t year, uint8_t month);
bool rtc_is_valid(const rtc_time_t *t);

/* Секунды эпохи; для некорректной даты возвращает 0. */
uint32_t rtc_to_epoch(const rtc_time_t *t);
void rtc_from_epoch(uint32_t epoch, rtc_time_t *t);

#endif /* RTC_H */
