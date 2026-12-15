/* Реализация battery.h для эмулятора: напряжение задаёт панель имитации. */
#include "battery_web.h"

#include "../battery.h"

#define BATTERY_MIN_MV     1500u
#define BATTERY_MAX_MV     3300u
#define BATTERY_DEFAULT_MV 3000u

static uint16_t battery_mv = BATTERY_DEFAULT_MV;

void battery_sim_reset(void)
{
    battery_mv = BATTERY_DEFAULT_MV;
}

void battery_sim_set_mv(uint16_t mv)
{
    if (mv < BATTERY_MIN_MV) {
        mv = BATTERY_MIN_MV;
    }
    if (mv > BATTERY_MAX_MV) {
        mv = BATTERY_MAX_MV;
    }
    battery_mv = mv;
}

uint16_t battery_sim_mv(void)
{
    return battery_mv;
}

uint16_t battery_read_mv(void)
{
    return battery_mv;
}
