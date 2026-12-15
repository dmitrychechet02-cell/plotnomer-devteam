/* Реализация rs485.h для эмулятора: запрос получает модель датчика. */
#include "../rs485.h"

#include "../../measure/sensor_sim.h"

rs485_status_t rs485_transact(const uint8_t *req, uint8_t req_len, uint8_t *resp, uint8_t resp_cap,
                              uint8_t *resp_len)
{
    return sensor_sim_exchange(req, req_len, resp, resp_cap, resp_len) ? RS485_OK : RS485_TIMEOUT;
}
