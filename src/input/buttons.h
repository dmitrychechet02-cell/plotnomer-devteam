#ifndef BUTTONS_H
#define BUTTONS_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Восемь кнопок головного устройства плотномера (ревизия 2 платы):
 *   Вкл/выкл, Вверх, Вниз, Влево, Вправо, ОК, Назад, Заряд.
 * Модуль превращает нажатия/отпускания и ход времени в события:
 *   ВВЕРХ/ВНИЗ/ВЛЕВО/ВПРАВО — сразу при нажатии и с автоповтором;
 *   ОК   — при отпускании (короткое нажатие) или удержание OK_HOLD;
 *   ПИТАНИЕ — при отпускании (короткое) или удержание POWER_HOLD;
 *   НАЗАД/ЗАРЯД — при нажатии.
 * Антидребезг — задача драйвера кнопок на плате; сюда приходят чистые фронты.
 */
#define BUTTONS_HOLD_MS         1500u
#define BUTTONS_OK_HOLD_MS      1000u
#define BUTTONS_REPEAT_DELAY_MS 500u
#define BUTTONS_REPEAT_MS       100u
#define BUTTONS_QUEUE_SIZE      16u

typedef enum {
    BTN_POWER = 0,
    BTN_UP,
    BTN_DOWN,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_OK,
    BTN_BACK,
    BTN_CHARGE,
    BTN_COUNT
} btn_id_t;

typedef enum {
    BTN_EV_NONE = 0,
    BTN_EV_UP,
    BTN_EV_DOWN,
    BTN_EV_LEFT,
    BTN_EV_RIGHT,
    BTN_EV_OK,
    BTN_EV_BACK,
    BTN_EV_CHARGE,
    BTN_EV_POWER,
    BTN_EV_POWER_HOLD,
    BTN_EV_OK_HOLD,
} btn_event_t;

void buttons_init(void);
void buttons_set(btn_id_t btn, bool down);
void buttons_tick(uint32_t elapsed_ms);
btn_event_t buttons_pop(void);

/* Сколько раз сработал автоповтор у удерживаемой кнопки (0 — первое нажатие). */
uint16_t buttons_repeats(btn_id_t btn);
bool buttons_is_down(btn_id_t btn);
bool buttons_any_down(void);

#endif /* BUTTONS_H */
