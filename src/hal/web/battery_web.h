#ifndef BATTERY_WEB_H
#define BATTERY_WEB_H

#include <stdint.h>

void battery_sim_reset(void);
void battery_sim_set_mv(uint16_t mv);
uint16_t battery_sim_mv(void);

#endif /* BATTERY_WEB_H */
