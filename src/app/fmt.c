#include "fmt.h"

#include "../gfx/gfx.h"

char *fmt_density(int32_t mkg_m3, uint8_t unit, uint8_t frac_kg, char *buf)
{
    if (unit == FMT_DENSITY_G_CM3) {
        int64_t v = mkg_m3;
        int64_t mag = v < 0 ? -v : v;
        mag = (mag + 500) / 1000; /* 1 кг/м³ = 0.001 г/см³, округление от нуля */
        int32_t g_x1000 = (int32_t)(v < 0 ? -mag : mag);
        return fmt_fixed(g_x1000, 3u, 3u, buf);
    }
    return fmt_fixed(mkg_m3, 3u, frac_kg, buf);
}

char *fmt_append(char *dst, const char *src)
{
    while (*src != '\0') {
        *dst++ = *src++;
    }
    *dst = '\0';
    return dst;
}

static int64_t fmt_pow10(uint8_t n)
{
    int64_t p = 1;
    for (uint8_t i = 0; i < n; i++) {
        p *= 10;
    }
    return p;
}

char *fmt_fixed(int32_t value, uint8_t frac_in, uint8_t frac_out, char *buf)
{
    if (frac_out > frac_in) {
        frac_out = frac_in;
    }
    int64_t v = value;
    int64_t mag = v < 0 ? -v : v;
    int64_t div = fmt_pow10((uint8_t)(frac_in - frac_out));
    mag = (mag + div / 2) / div; /* округление от нуля */

    int64_t scale = fmt_pow10(frac_out);
    int64_t whole = mag / scale;
    int64_t frac = mag % scale;

    /* Собираем справа налево: дробная часть с ведущими нулями, точка, целая, знак. */
    char tmp[FMT_BUF_SIZE];
    uint8_t n = 0;
    for (uint8_t i = 0; i < frac_out; i++) {
        tmp[n++] = (char)('0' + (char)(frac % 10));
        frac /= 10;
    }
    if (frac_out > 0u) {
        tmp[n++] = '.';
    }
    do {
        tmp[n++] = (char)('0' + (char)(whole % 10));
        whole /= 10;
    } while (whole > 0 && n < FMT_BUF_SIZE - 2u);
    if (v < 0 && mag != 0) {
        tmp[n++] = '-';
    }
    for (uint8_t i = 0; i < n; i++) {
        buf[i] = tmp[n - 1u - i];
    }
    buf[n] = '\0';
    return buf;
}

static char *put2(char *p, uint8_t v)
{
    *p++ = (char)('0' + (char)((v / 10u) % 10u));
    *p++ = (char)('0' + (char)(v % 10u));
    return p;
}

char *fmt_percent(char *buf, uint8_t pct)
{
    char num[FMT_BUF_SIZE];
    char *p = fmt_append(buf, gfx_itoa((int32_t)pct, num));
    fmt_append(p, "%");
    return buf;
}

char *fmt_version(char *buf, uint16_t version)
{
    char num[FMT_BUF_SIZE];
    char *p = fmt_append(buf, gfx_itoa((int32_t)(version >> 8), num));
    p = fmt_append(p, ".");
    gfx_itoa((int32_t)(version & 0xFFu), num);
    fmt_append(p, num);
    return buf;
}

char *fmt_datetime(char *buf, uint16_t year, uint8_t month, uint8_t day, uint8_t hour,
                   uint8_t minute, uint8_t second, bool with_seconds)
{
    char *p = buf;
    p = put2(p, day);
    *p++ = '.';
    p = put2(p, month);
    *p++ = '.';
    p = put2(p, (uint8_t)((year / 100u) % 100u));
    p = put2(p, (uint8_t)(year % 100u));
    *p++ = ' ';
    p = put2(p, hour);
    *p++ = ':';
    p = put2(p, minute);
    if (with_seconds) {
        *p++ = ':';
        p = put2(p, second);
    }
    *p = '\0';
    return buf;
}
