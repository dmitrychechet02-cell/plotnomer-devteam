#include "../../src/time/rtc.h"
#include "tt.h"

TT_TEST(rtc_leap_years_and_month_lengths)
{
    TT_ASSERT(rtc_is_leap(2000));
    TT_ASSERT(!rtc_is_leap(2100));
    TT_ASSERT(rtc_is_leap(2024));
    TT_ASSERT(!rtc_is_leap(2025));
    TT_ASSERT_EQ(rtc_days_in_month(2024, 2), 29u);
    TT_ASSERT_EQ(rtc_days_in_month(2025, 2), 28u);
    TT_ASSERT_EQ(rtc_days_in_month(2025, 12), 31u);
    TT_ASSERT_EQ(rtc_days_in_month(2025, 0), 0u);
    TT_ASSERT_EQ(rtc_days_in_month(2025, 13), 0u);
}

TT_TEST(rtc_epoch_known_values)
{
    rtc_time_t t = {.year = 2026, .month = 1, .day = 1, .hour = 0, .minute = 0, .second = 0};
    TT_ASSERT_EQ(rtc_to_epoch(&t), 1767225600u);
    t.hour = 1;
    TT_ASSERT_EQ(rtc_to_epoch(&t), 1767225600u + 3600u);
    t = (rtc_time_t){.year = 2024, .month = 2, .day = 29, .hour = 12, .minute = 0, .second = 0};
    rtc_time_t back;
    rtc_from_epoch(rtc_to_epoch(&t), &back);
    TT_ASSERT_EQ(back.year, 2024u);
    TT_ASSERT_EQ(back.month, 2u);
    TT_ASSERT_EQ(back.day, 29u);
    TT_ASSERT_EQ(back.hour, 12u);
}

TT_TEST(rtc_roundtrip_edges)
{
    rtc_time_t t = {.year = 2099, .month = 12, .day = 31, .hour = 23, .minute = 59, .second = 59};
    rtc_time_t back;
    rtc_from_epoch(rtc_to_epoch(&t), &back);
    TT_ASSERT_EQ(back.year, 2099u);
    TT_ASSERT_EQ(back.month, 12u);
    TT_ASSERT_EQ(back.day, 31u);
    TT_ASSERT_EQ(back.hour, 23u);
    TT_ASSERT_EQ(back.minute, 59u);
    TT_ASSERT_EQ(back.second, 59u);
    t = (rtc_time_t){.year = 2000, .month = 1, .day = 1, .hour = 0, .minute = 0, .second = 0};
    TT_ASSERT_EQ(rtc_to_epoch(&t), 946684800u);
}

TT_TEST(rtc_invalid_dates)
{
    rtc_time_t t = {.year = 2025, .month = 2, .day = 29, .hour = 0, .minute = 0, .second = 0};
    TT_ASSERT(!rtc_is_valid(&t));
    TT_ASSERT_EQ(rtc_to_epoch(&t), 0u);
    t.month = 13u;
    TT_ASSERT(!rtc_is_valid(&t));
    t = (rtc_time_t){.year = 2025, .month = 1, .day = 1, .hour = 24, .minute = 0, .second = 0};
    TT_ASSERT(!rtc_is_valid(&t));
}
