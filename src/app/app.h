#ifndef APP_H
#define APP_H

#include <stdbool.h>
#include <stdint.h>

#include "../gfx/gfx.h"
#include "../input/buttons.h"
#include "../journal/journal.h"
#include "../measure/sensor_sim.h"
#include "../menu/menu.h"
#include "../protocol/protocol.h"

#define APP_VERSION  "0.1.0"
#define APP_TOAST_MS 1500u

#define APP_SCREEN_TIMEOUT_COUNT 5u
#define APP_POLL_COUNT           8u
#define APP_LOG_COUNT            6u
#define APP_BAUD_COUNT           5u

typedef struct {
    int16_t brightness;     /* 1..10 */
    uint8_t lang;           /* lang_t */
    uint8_t density_unit;   /* FMT_DENSITY_*: кг/м³ или г/см³ */
    uint8_t screen_timeout; /* индекс APP_SCREEN_TIMEOUT_COUNT */
    uint8_t poll;           /* индекс APP_POLL_COUNT */
    uint8_t log_interval;   /* индекс APP_LOG_COUNT */
    int16_t alarm_low;      /* кг/м³ */
    int16_t alarm_high;     /* кг/м³ */
    bool alarm_enabled;
    bool buzzer_enabled;
    uint8_t sensor_addr;     /* текущий адрес, с которым работает обмен */
    int16_t sensor_addr_new; /* выбранный в меню, применяется кнопкой «Применить» */
    uint8_t sensor_baud;     /* текущий код скорости (0..4) */
    uint8_t sensor_baud_new; /* выбранный в меню */
    uint8_t cal_medium;      /* 0 — воздух, 1 — вода */
    int16_t cal_ref_d10;     /* эталон, кг/м³ ×10 */
    bool recording;          /* идёт запись журнала */
    proto_config_t cal_cfg;  /* конфигурация, полученная от датчика */
    bool cal_cfg_valid;
} app_settings_t;

typedef struct {
    int32_t density_mkg_m3; /* кг/м³ ×1000 */
    int16_t temp_c100;      /* сотые °C */
    uint16_t status;        /* битовая маска PROTO_ST_* */
    uint32_t raw;           /* сырое значение датчика */
    uint8_t quality;        /* 0..100 % */
    bool have_meas;         /* был хотя бы один разобранный ответ GET_MEAS */
    bool link_ok;
    uint8_t fail_cycles; /* неудачных циклов опроса подряд */
    uint8_t error_code;  /* последний код ошибки от датчика (0 — нет) */
    uint32_t ok_count;
    uint32_t crc_err_count;
    uint32_t timeout_count;
    uint32_t frame_err_count;
    uint32_t error_count;
    uint16_t battery_mv;
    bool alarm_active;
    uint32_t poll_age_ms; /* время с последнего цикла опроса */
    uint32_t sensor_seq;  /* последний SEQ запроса */
    proto_info_t info;
    bool info_valid;
    proto_diag_t diag;
    bool diag_valid;
} app_meas_t;

/* Идентификаторы экранов — для эмулятора и тестов (тот же порядок в web/emulator.js). */
typedef enum {
    APP_SCREEN_HOME = 0,
    APP_SCREEN_MENU = 1,
    APP_SCREEN_JOURNAL_VIEW = 2,
    APP_SCREEN_JOURNAL_STATE = 3,
    APP_SCREEN_CALIB = 4,
    APP_SCREEN_CALIB_DATA = 5,
    APP_SCREEN_DIAG = 6,
    APP_SCREEN_ABOUT = 7,
    APP_SCREEN_CONFIRM = 8,
    APP_SCREEN_BATTERY = 9,
    APP_SCREEN_DATETIME = 10,
    APP_SCREEN_OFF = 11,
} app_screen_id_t;

void app_init(void);
/* Физическая кнопка: нажата (down=true) или отпущена. */
void app_button(btn_id_t btn, bool down);
/* Логическое событие меню напрямую (для тестов и отладки). */
void app_key(ui_key_t key);
void app_tick(uint32_t elapsed_ms);
void app_render(void);

const gfx_t *app_gfx(void);
const menu_nav_t *app_nav(void);
const app_settings_t *app_settings(void);
const app_meas_t *app_meas(void);
app_screen_id_t app_screen_id(void);
bool app_is_on(void);
bool app_screen_on(void);
bool app_meas_valid(void);
bool app_alarm_active(void);
uint32_t app_screen_timeout_ms(void);
uint32_t app_poll_ms(void);
uint32_t app_log_ms(void);
uint32_t app_clock_epoch(void);
void app_clock_set(uint32_t epoch);
void app_poll_now(void);
uint8_t app_battery_percent(void);

/* Журнал: доступ для экранов, эмулятора и тестов. */
uint32_t app_journal_count(void);
uint32_t app_journal_capacity(void);
const journal_entry_t *app_journal_at(uint32_t idx);
void app_journal_clear(void);

#endif /* APP_H */
