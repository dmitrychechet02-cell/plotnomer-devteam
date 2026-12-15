#include <string.h>

#include "../../src/app/fmt.h"
#include "tt.h"

TT_TEST(fmt_fixed_basic)
{
    char b[FMT_BUF_SIZE];
    TT_ASSERT_STR(fmt_fixed(2345, 2, 2, b), "23.45");
    TT_ASSERT_STR(fmt_fixed(2345, 2, 1, b), "23.5"); /* округление от нуля */
    TT_ASSERT_STR(fmt_fixed(2344, 2, 1, b), "23.4");
    TT_ASSERT_STR(fmt_fixed(2345, 2, 0, b), "23");
    TT_ASSERT_STR(fmt_fixed(5, 2, 2, b), "0.05");
    TT_ASSERT_STR(fmt_fixed(0, 2, 1, b), "0.0");
    TT_ASSERT_STR(fmt_fixed(85000, 2, 1, b), "850.0");
}

TT_TEST(fmt_fixed_negative)
{
    char b[FMT_BUF_SIZE];
    TT_ASSERT_STR(fmt_fixed(-2345, 2, 1, b), "-23.5");
    TT_ASSERT_STR(fmt_fixed(-20000, 2, 1, b), "-200.0");
    TT_ASSERT_STR(fmt_fixed(-5, 2, 2, b), "-0.05");
    TT_ASSERT_STR(fmt_fixed(-4, 2, 1, b), "0.0"); /* «минус ноль» не показываем */
    TT_ASSERT_STR(fmt_fixed(-5, 2, 1, b), "-0.1");
}

TT_TEST(fmt_fixed_milliohms_and_extremes)
{
    char b[FMT_BUF_SIZE];
    TT_ASSERT_STR(fmt_fixed(1097347, 3, 2, b), "1097.35");
    TT_ASSERT_STR(fmt_fixed(2147483647, 3, 2, b), "2147483.65");
    TT_ASSERT_STR(fmt_fixed(-2147483647 - 1, 0, 0, b), "-2147483648");
    TT_ASSERT_STR(fmt_fixed(42, 0, 3, b), "42"); /* frac_out ограничивается frac_in */
}

TT_TEST(fmt_density_units_and_rounding)
{
    char b[FMT_BUF_SIZE];
    TT_ASSERT_STR(fmt_density(1000000, FMT_DENSITY_KG_M3, 2, b), "1000.00");
    TT_ASSERT_STR(fmt_density(1000000, FMT_DENSITY_G_CM3, 2, b), "1.000");
    TT_ASSERT_STR(fmt_density(1007500, FMT_DENSITY_KG_M3, 2, b), "1007.50");
    TT_ASSERT_STR(fmt_density(1007500, FMT_DENSITY_G_CM3, 2, b), "1.008");
    TT_ASSERT_STR(fmt_density(999500, FMT_DENSITY_G_CM3, 2, b), "1.000"); /* 999.5 → 1000 */
    TT_ASSERT_STR(fmt_density(499, FMT_DENSITY_G_CM3, 1, b), "0.000");
    TT_ASSERT_STR(fmt_density(500, FMT_DENSITY_G_CM3, 1, b), "0.001");
    TT_ASSERT_STR(fmt_density(-1007500, FMT_DENSITY_G_CM3, 2, b), "-1.008");
    TT_ASSERT_STR(fmt_density(0, FMT_DENSITY_KG_M3, 1, b), "0.0");
}

TT_TEST(fmt_append_chains)
{
    char b[32];
    char *p = fmt_append(b, "R ");
    p = fmt_append(p, "1000");
    fmt_append(p, " Ом");
    TT_ASSERT_STR(b, "R 1000 Ом");
}

TT_TEST(fmt_percent_and_version)
{
    char b[FMT_BUF_SIZE];
    TT_ASSERT_STR(fmt_percent(b, 0), "0%");
    TT_ASSERT_STR(fmt_percent(b, 83), "83%");
    TT_ASSERT_STR(fmt_percent(b, 100), "100%");
    TT_ASSERT_STR(fmt_version(b, 0x0100u), "1.0");
    TT_ASSERT_STR(fmt_version(b, 0x0203u), "2.3");
}

TT_TEST(fmt_datetime_strings)
{
    char b[FMT_DT_BUF_SIZE];
    TT_ASSERT_STR(fmt_datetime(b, 2026, 12, 14, 8, 5, 9, false), "14.12.2026 08:05");
    TT_ASSERT_STR(fmt_datetime(b, 2026, 1, 2, 23, 59, 7, true), "02.01.2026 23:59:07");
}
