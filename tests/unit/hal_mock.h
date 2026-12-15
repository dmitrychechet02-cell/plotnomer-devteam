#ifndef HAL_MOCK_H
#define HAL_MOCK_H

#include <stdint.h>

void hal_mock_reset(void);
void hal_mock_set_battery(uint16_t mv);
uint32_t hal_mock_beep_count(void);
uint32_t hal_mock_last_beep(void);

#endif /* HAL_MOCK_H */
