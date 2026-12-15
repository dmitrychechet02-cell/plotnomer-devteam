#include "rtc.h"

#define RTC_YEAR_MIN        1970u
#define RTC_YEAR_MAX        2099u
#define RTC_SECONDS_PER_DAY 86400u

static const uint8_t month_days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

bool rtc_is_leap(uint16_t year)
{
    return (year % 4u == 0u && year % 100u != 0u) || year % 400u == 0u;
}

uint8_t rtc_days_in_month(uint16_t year, uint8_t month)
{
    if (month < 1u || month > 12u) {
        return 0u;
    }
    if (month == 2u && rtc_is_leap(year)) {
        return 29u;
    }
    return month_days[month - 1u];
}

bool rtc_is_valid(const rtc_time_t *t)
{
    if (t->year < RTC_YEAR_MIN || t->year > RTC_YEAR_MAX) {
        return false;
    }
    if (t->month < 1u || t->month > 12u) {
        return false;
    }
    if (t->day < 1u || t->day > rtc_days_in_month(t->year, t->month)) {
        return false;
    }
    if (t->hour > 23u || t->minute > 59u || t->second > 59u) {
        return false;
    }
    return true;
}

uint32_t rtc_to_epoch(const rtc_time_t *t)
{
    if (!rtc_is_valid(t)) {
        return 0u;
    }
    uint32_t days = 0u;
    for (uint16_t y = RTC_YEAR_MIN; y < t->year; y++) {
        days += rtc_is_leap(y) ? 366u : 365u;
    }
    for (uint8_t m = 1u; m < t->month; m++) {
        days += rtc_days_in_month(t->year, m);
    }
    days += (uint32_t)(t->day - 1u);
    return days * RTC_SECONDS_PER_DAY + (uint32_t)t->hour * 3600u + (uint32_t)t->minute * 60u +
           (uint32_t)t->second;
}

void rtc_from_epoch(uint32_t epoch, rtc_time_t *t)
{
    uint32_t days = epoch / RTC_SECONDS_PER_DAY;
    uint32_t rem = epoch % RTC_SECONDS_PER_DAY;
    t->hour = (uint8_t)(rem / 3600u);
    rem %= 3600u;
    t->minute = (uint8_t)(rem / 60u);
    t->second = (uint8_t)(rem % 60u);

    uint16_t year = RTC_YEAR_MIN;
    while (days >= (rtc_is_leap(year) ? 366u : 365u) && year < RTC_YEAR_MAX) {
        days -= rtc_is_leap(year) ? 366u : 365u;
        year++;
    }
    t->year = year;
    uint8_t month = 1u;
    while (days >= rtc_days_in_month(year, month) && month < 12u) {
        days -= rtc_days_in_month(year, month);
        month++;
    }
    t->month = month;
    t->day = (uint8_t)(days + 1u);
}
