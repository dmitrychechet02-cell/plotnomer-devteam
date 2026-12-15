/* Заглушки HAL для тестов приложения: RS-485 к модели датчика, батарея, бузер. */
#include "hal_mock.h"

#include "../../src/hal/battery.h"
#include "../../src/hal/buzzer.h"
#include "../../src/hal/rs485.h"
#include "../../src/measure/sensor_sim.h"

static uint16_t mock_battery_mv = 3000u;
static uint32_t mock_beep_count;
static uint32_t mock_last_beep;

void hal_mock_reset(void)
{
    mock_battery_mv = 3000u;
    mock_beep_count = 0u;
    mock_last_beep = 0u;
}

void hal_mock_set_battery(uint16_t mv)
{
    mock_battery_mv = mv;
}

uint32_t hal_mock_beep_count(void)
{
    return mock_beep_count;
}

uint32_t hal_mock_last_beep(void)
{
    return mock_last_beep;
}

rs485_status_t rs485_transact(const uint8_t *req, uint8_t req_len, uint8_t *resp, uint8_t resp_cap,
                              uint8_t *resp_len)
{
    return sensor_sim_exchange(req, req_len, resp, resp_cap, resp_len) ? RS485_OK : RS485_TIMEOUT;
}

uint16_t battery_read_mv(void)
{
    return mock_battery_mv;
}

void buzzer_beep(buzzer_pattern_t pattern)
{
    mock_beep_count++;
    mock_last_beep = (uint32_t)pattern;
}
