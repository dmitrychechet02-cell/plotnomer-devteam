#ifndef RS485_H
#define RS485_H

#include <stdint.h>

/*
 * Полудуплексный обмен кадром по RS-485: передать запрос и дождаться ответа.
 * Реализации: hal/web/rs485_web.c (модель датчика), на плате — драйвер USART+DMA.
 * req_len и ответ не больше PROTO_MAX_FRAME (72 байта).
 */
typedef enum {
    RS485_OK = 0,
    RS485_TIMEOUT,
} rs485_status_t;

rs485_status_t rs485_transact(const uint8_t *req, uint8_t req_len, uint8_t *resp, uint8_t resp_cap,
                              uint8_t *resp_len);

#endif /* RS485_H */
