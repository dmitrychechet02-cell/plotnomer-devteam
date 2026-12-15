#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Протокол RS-485 головного устройства плотномера «Прецизия» (ПРО-ГУ-001). */

#define PROTO_SOF         0xA5u
#define PROTO_VER         0x01u
#define PROTO_HEADER_LEN  6u
#define PROTO_OVERHEAD    8u /* SOF, VER, ADDR, CMD, SEQ, LEN, CRC16 */
#define PROTO_MAX_PAYLOAD 64u
#define PROTO_MAX_FRAME   (PROTO_HEADER_LEN + PROTO_MAX_PAYLOAD + 2u)

/* Команды запросов. Ответ повторяет код с установленным битом 0x80. */
typedef enum {
    PROTO_CMD_GET_MEAS = 0x01,
    PROTO_CMD_GET_INFO = 0x02,
    PROTO_CMD_GET_CONFIG = 0x03,
    PROTO_CMD_SET_CONFIG = 0x04,
    PROTO_CMD_CAL_START = 0x05,
    PROTO_CMD_CAL_STOP = 0x06,
    PROTO_CMD_ZERO = 0x07,
    PROTO_CMD_RESET = 0x0A,
    PROTO_CMD_GET_DIAG = 0x0B,
    PROTO_CMD_SET_ADDR = 0x0C,
    PROTO_CMD_SET_BAUD = 0x0D,
    PROTO_CMD_ERROR = 0xFF, /* ответ об ошибке: payload orig_cmd, err_code, detail[2] */
} proto_cmd_t;

typedef enum {
    PROTO_ERR_OK = 0,
    PROTO_ERR_SHORT,
    PROTO_ERR_SOF,
    PROTO_ERR_VER,
    PROTO_ERR_LEN,
    PROTO_ERR_CRC,
} proto_err_t;

/* Биты поля status ответа GET_MEAS. */
#define PROTO_ST_VALID      (1u << 0)
#define PROTO_ST_OVERHEAT   (1u << 1)
#define PROTO_ST_UNDERCOOL  (1u << 2)
#define PROTO_ST_NO_CAL     (1u << 3)
#define PROTO_ST_OUT_RANGE  (1u << 4)
#define PROTO_ST_SENSOR_ERR (1u << 5)
#define PROTO_ST_LOW_SUPPLY (1u << 6)
#define PROTO_ST_CALIBRATE  (1u << 7)

typedef enum {
    PROTO_ERRC_CRC = 0x01,
    PROTO_ERRC_UNKNOWN_CMD = 0x02,
    PROTO_ERRC_BAD_PARAM = 0x03,
    PROTO_ERRC_BUSY = 0x04,
    PROTO_ERRC_NO_CAL = 0x05,
    PROTO_ERRC_SENSOR = 0x06,
    PROTO_ERRC_OUT_RANGE = 0x07,
    PROTO_ERRC_BAD_ADDR = 0x08,
} proto_errc_t;

typedef struct {
    uint8_t addr;
    uint8_t cmd;
    uint8_t seq;
    uint8_t len;
    uint8_t payload[PROTO_MAX_PAYLOAD];
} proto_frame_t;

/* GET_MEAS: плотность в кг/м³ ×1000 (милли-кг/м³), температура в сотых °C. */
typedef struct {
    int32_t density_mkg_m3;
    int16_t temp_c100;
    uint16_t status;
    uint32_t raw;
    uint8_t quality;
    uint8_t reserved;
    uint16_t reserved2;
} proto_meas_t;

/* GET_CONFIG/SET_CONFIG: 8 коэффициентов, ноль (кг/м³ ×1000) и наклон (×1000). */
typedef struct {
    int32_t coeff[8];
    int32_t zero_mkg_m3;
    int32_t span_x1000;
} proto_config_t;

typedef struct {
    char serial[13]; /* 12 символов + '\0' */
    uint16_t fw;
    uint16_t hw;
} proto_info_t;

typedef struct {
    uint32_t crc_err;
    uint32_t timeout;
    uint16_t temp_mcu_c100;
    uint8_t flags;
} proto_diag_t;

uint16_t proto_crc16(const uint8_t *data, size_t len);

/* Собрать кадр в out (>= PROTO_MAX_FRAME). Возвращает длину кадра или 0. */
uint8_t proto_encode(uint8_t *out, uint8_t addr, uint8_t cmd, uint8_t seq, const uint8_t *payload,
                     uint8_t payload_len);
/* Разобрать ровно один кадр длиной len; проверяет SOF, VER, длину и CRC. */
proto_err_t proto_decode(const uint8_t *buf, uint8_t len, proto_frame_t *out);

/* Кодирование/разбор payload. Возвращают false, если длина не совпала. */
uint8_t proto_put_meas(uint8_t *out, const proto_meas_t *m);
bool proto_get_meas(const uint8_t *in, uint8_t len, proto_meas_t *m);
uint8_t proto_put_config(uint8_t *out, const proto_config_t *c);
bool proto_get_config(const uint8_t *in, uint8_t len, proto_config_t *c);
uint8_t proto_put_info(uint8_t *out, const proto_info_t *i);
bool proto_get_info(const uint8_t *in, uint8_t len, proto_info_t *i);
uint8_t proto_put_diag(uint8_t *out, const proto_diag_t *d);
bool proto_get_diag(const uint8_t *in, uint8_t len, proto_diag_t *d);

/* Ответ об ошибке: payload orig_cmd, err_code, detail[2]. */
bool proto_get_error(const uint8_t *in, uint8_t len, uint8_t *orig_cmd, uint8_t *err_code);

#endif /* PROTOCOL_H */
