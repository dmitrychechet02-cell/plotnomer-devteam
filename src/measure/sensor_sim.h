#ifndef SENSOR_SIM_H
#define SENSOR_SIM_H

#include <stdbool.h>
#include <stdint.h>

#include "../protocol/protocol.h"

/*
 * Модель выносного датчика плотности по протоколу ПРО-ГУ-001.
 * Общая для эмулятора (hal/web/rs485_web.c) и unit-тестов.
 */

typedef enum {
    SENSOR_LINK_OK = 0,      /* обмен исправен */
    SENSOR_LINK_TIMEOUT,     /* датчик не отвечает */
    SENSOR_LINK_BAD_CRC,     /* ответ с битой CRC */
    SENSOR_LINK_BAD_ADDR,    /* ответ с чужим адресом */
    SENSOR_LINK_BAD_SEQ,     /* ответ с чужим SEQ */
    SENSOR_LINK_ERROR_REPLY, /* кадр ERROR вместо измерения */
} sensor_link_fault_t;

typedef enum {
    SENSOR_FAULT_NONE = 0,
    SENSOR_FAULT_OVERHEAT,
    SENSOR_FAULT_UNDERCOOL,
    SENSOR_FAULT_NO_CAL,
    SENSOR_FAULT_OUT_RANGE,
    SENSOR_FAULT_SENSOR_ERR,
    SENSOR_FAULT_LOW_SUPPLY,
    SENSOR_FAULT_CALIBRATING,
    SENSOR_FAULT_COUNT
} sensor_fault_t;

#define SENSOR_ADDR_DEFAULT 1u
#define SENSOR_BAUD_DEFAULT 1u /* код 1 = 19200 */

void sensor_sim_reset(void);

void sensor_sim_set_density(int32_t mkg_m3); /* кг/м³ ×1000 */
int32_t sensor_sim_density(void);
void sensor_sim_set_temp(int16_t c100);
int16_t sensor_sim_temp(void);
void sensor_sim_set_fault(sensor_fault_t fault);
sensor_fault_t sensor_sim_fault(void);
void sensor_sim_set_link_fault(sensor_link_fault_t fault);
sensor_link_fault_t sensor_sim_link_fault(void);
void sensor_sim_set_data_error(bool on);
bool sensor_sim_data_error(void);
void sensor_sim_set_address(uint8_t addr);
uint8_t sensor_sim_address(void);
void sensor_sim_set_baud(uint8_t baud_code);
uint8_t sensor_sim_baud(void);

/* Значение после калибровки датчика (то, что уходит в GET_MEAS). */
int32_t sensor_sim_measured_mkg(void);

/* Обработать запрос; false — ответа нет (таймаут). */
bool sensor_sim_exchange(const uint8_t *req, uint8_t req_len, uint8_t *resp, uint8_t resp_cap,
                         uint8_t *resp_len);

#endif /* SENSOR_SIM_H */
