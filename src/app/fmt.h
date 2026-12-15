#ifndef FMT_H
#define FMT_H

#include <stdbool.h>
#include <stdint.h>

#define FMT_BUF_SIZE    16u
#define FMT_DT_BUF_SIZE 24u

/* Единицы отображения плотности. */
#define FMT_DENSITY_KG_M3 0u
#define FMT_DENSITY_G_CM3 1u

/*
 * Плотность в строку: mkg_m3 — кг/м³ ×1000. В кг/м³ выводится frac_kg знаков,
 * в г/см³ — всегда 3 знака (0.001 г/см³ = 1 кг/м³), с округлением от нуля.
 * buf >= FMT_BUF_SIZE. Возвращает buf.
 */
char *fmt_density(int32_t mkg_m3, uint8_t unit, uint8_t frac_kg, char *buf);

/*
 * Число с фиксированной точкой в строку.
 * value — целое, у которого frac_in знаков после запятой (2345 при frac_in=2 — это 23.45);
 * frac_out — сколько знаков вывести (не больше frac_in), лишние округляются от нуля.
 * buf >= FMT_BUF_SIZE. Возвращает buf.
 */
char *fmt_fixed(int32_t value, uint8_t frac_in, uint8_t frac_out, char *buf);

/* Дописать src в конец строки dst (dst указывает на её '\0'); возвращает новый конец. */
char *fmt_append(char *dst, const char *src);

/*
 * «ДД.ММ.ГГГГ ЧЧ:ММ» или «ДД.ММ.ГГГГ ЧЧ:ММ:СС».
 * buf >= FMT_DT_BUF_SIZE. Возвращает buf.
 */
char *fmt_datetime(char *buf, uint16_t year, uint8_t month, uint8_t day, uint8_t hour,
                   uint8_t minute, uint8_t second, bool with_seconds);

/* «83%»: buf >= FMT_BUF_SIZE. Возвращает buf. */
char *fmt_percent(char *buf, uint8_t pct);

/* Версия из u16 «старший байт.младший байт»: «1.2». buf >= FMT_BUF_SIZE. Возвращает buf. */
char *fmt_version(char *buf, uint16_t version);

#endif /* FMT_H */
