/* Внутренние связи модулей src/app — не для использования снаружи. */
#ifndef APP_PRIV_H
#define APP_PRIV_H

#include "app.h"

/* Состояние приложения (app.c). */
extern app_settings_t app_cfg;
extern app_meas_t app_m;
extern menu_nav_t app_menu;

/* Всплывающее сообщение по центру экрана на APP_TOAST_MS. */
void app_toast(uint16_t str_id);
/* Сколько раз сработал автоповтор у удерживаемой стрелки (для ускорения ввода). */
uint16_t app_key_repeats(void);

/* Окно «Да/Нет»: при «Да» вызывает on_yes. */
void app_confirm(uint16_t question, void (*on_yes)(void));

/* Отрисовка главного экрана (screens.c). */
void app_draw_home(gfx_t *g);
/* Строка «подпись — значение» с выравниванием значения по правому краю. */
void app_row(gfx_t *g, int16_t y, const char *label, const char *value);

/* Ответ на запрос к датчику. */
typedef enum {
    APP_SENSOR_OK = 0,
    APP_SENSOR_TIMEOUT,
    APP_SENSOR_CRC,
    APP_SENSOR_FRAME,
    APP_SENSOR_ERROR, /* датчик ответил кадром ERROR */
} app_sensor_result_t;

/* Команда датчику с повторами; в resp копируется payload ответа (без кадра). */
app_sensor_result_t app_sensor_command(uint8_t cmd, const uint8_t *payload, uint8_t len,
                                       uint8_t *resp, uint8_t *resp_len, uint8_t attempts);
uint8_t app_last_sensor_error(void);
bool app_fetch_config(void);
bool app_fetch_info(void);
bool app_fetch_diag(void);
bool app_send_config(const proto_config_t *cfg);

/* Вспомогательные значения настроек. */
uint32_t app_baud_rate(void);
uint32_t app_screen_timeout_ms(void);
uint32_t app_poll_ms(void);
uint32_t app_log_ms(void);

/* Строка основного предупреждения/ошибки датчика/батареи (0 — всё в порядке). */
uint16_t app_warning_str(void);
/* Основной статус по битовой маске датчика (для диагностики и журнала). */
uint16_t app_sensor_status_str(uint16_t status);

/* Экраны (screens.c, calib_wizard.c, journal_view.c). */
extern const menu_screen_t app_screen_diag;
extern const menu_screen_t app_screen_about;
extern const menu_screen_t app_screen_calib_data;
extern const menu_screen_t app_screen_confirm;
extern const menu_screen_t app_screen_battery;
extern const menu_screen_t app_screen_datetime;
extern const menu_screen_t app_screen_journal_view;
extern const menu_screen_t app_screen_journal_state;
extern const menu_screen_t app_screen_calib;

#endif /* APP_PRIV_H */
