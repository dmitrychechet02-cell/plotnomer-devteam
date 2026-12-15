#ifndef BATTERY_H
#define BATTERY_H

#include <stdint.h>

/* Напряжение питания 2×AA в милливольтах (на плате — АЦП с делителем). */
uint16_t battery_read_mv(void);

#endif /* BATTERY_H */
