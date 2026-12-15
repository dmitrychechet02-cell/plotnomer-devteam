/*
 * Приложение «Плотномер «Прецизия»: питание, кнопки, опрос датчика по RS-485,
 * журнал, тревоги, структура меню. Экраны — в screens.c, мастер калибровки —
 * в calib_wizard.c, просмотр журнала — в journal_view.c.
 */
#include "app.h"

#include <stddef.h>

#include "../hal/battery.h"
#include "../hal/buzzer.h"
#include "../hal/display.h"
#include "../hal/rs485.h"
#include "../time/rtc.h"
#include "app_priv.h"
#include "fmt.h"
#include "i18n.h"

#define APP_SENSOR_ATTEMPTS      3u
#define APP_LINK_LOST_CYCLES     3u
#define APP_ALARM_REBEEP_MS      5000u
#define APP_ALARM_HYSTERESIS_MKG 5000
#define APP_LOW_BATTERY_MV       2200u
#define APP_SHUTDOWN_MV          2000u
#define APP_POLL_MAX_PER_TICK    256u
#define APP_LOG_MAX_PER_TICK     256u

app_settings_t app_cfg;
app_meas_t app_m;
menu_nav_t app_menu;

static gfx_t gfx;
static bool powered;
static bool screen_on;
static bool in_menu;
static bool home_overlay;
static uint32_t idle_ms;
static uint32_t toast_ms;
static uint16_t toast_str;
static uint32_t clock_epoch;
static uint32_t clock_ms_acc;
static uint32_t poll_timer_ms;
static uint32_t log_timer_ms;
static uint32_t alarm_rebeep_ms;
static bool wake_ignore;
static bool low_batt_prev;
static journal_t journal;
static journal_entry_t journal_storage[JOURNAL_CAPACITY];

static const uint32_t poll_ms_table[APP_POLL_COUNT] = {500u,   1000u,  2000u,  5000u,
                                                       10000u, 20000u, 30000u, 60000u};
static const uint16_t poll_str_table[APP_POLL_COUNT] = {
    STR_POLL_05, STR_POLL_1,  STR_POLL_2,  STR_POLL_5,
    STR_POLL_10, STR_POLL_20, STR_POLL_30, STR_POLL_60,
};
static const uint32_t log_ms_table[APP_LOG_COUNT] = {1000u, 5000u, 10000u, 30000u, 60000u, 300000u};
static const uint16_t log_str_table[APP_LOG_COUNT] = {STR_LOG_1,  STR_LOG_5,  STR_LOG_10,
                                                      STR_LOG_30, STR_LOG_60, STR_LOG_300};
static const uint32_t timeout_ms_table[APP_SCREEN_TIMEOUT_COUNT] = {10000u, 20000u, 30000u, 60000u,
                                                                    120000u};
static const uint16_t timeout_str_table[APP_SCREEN_TIMEOUT_COUNT] = {STR_T10, STR_T20, STR_T30,
                                                                     STR_T60, STR_T120};
static const uint32_t baud_table[APP_BAUD_COUNT] = {9600u, 19200u, 38400u, 57600u, 115200u};
static const uint16_t baud_str_table[APP_BAUD_COUNT] = {STR_B9600, STR_B19200, STR_B38400,
                                                        STR_B57600, STR_B115200};
static const uint16_t lang_str_table[2] = {STR_LANG_RU, STR_LANG_EN};
static const uint16_t density_unit_str_table[2] = {STR_KG_M3, STR_G_CM3};
static const uint16_t medium_str_table[2] = {STR_AIR, STR_WATER};

/* ---------- настройки ---------- */

static void settings_defaults(void)
{
    app_cfg.brightness = 8;
    app_cfg.lang = LANG_RU;
    app_cfg.density_unit = FMT_DENSITY_KG_M3;
    app_cfg.screen_timeout = 3u; /* 60 с */
    app_cfg.poll = 4u;           /* 10 с */
    app_cfg.log_interval = 2u;   /* 10 с */
    app_cfg.alarm_low = 900;
    app_cfg.alarm_high = 1100;
    app_cfg.alarm_enabled = true;
    app_cfg.buzzer_enabled = true;
    app_cfg.sensor_addr = SENSOR_ADDR_DEFAULT;
    app_cfg.sensor_addr_new = SENSOR_ADDR_DEFAULT;
    app_cfg.sensor_baud = SENSOR_BAUD_DEFAULT;
    app_cfg.sensor_baud_new = SENSOR_BAUD_DEFAULT;
    app_cfg.cal_medium = 0u;
    app_cfg.cal_ref_d10 = 12; /* 1.2 кг/м³ */
    app_cfg.recording = false;
}

static void apply_settings(void)
{
    strings_set_lang((lang_t)app_cfg.lang);
    display_set_contrast((uint8_t)(app_cfg.brightness * 25 + 5));
}

static uint32_t app_clock_default(void)
{
    rtc_time_t t;
    t.year = 2026u;
    t.month = 1u;
    t.day = 1u;
    t.hour = 0u;
    t.minute = 0u;
    t.second = 0u;
    return rtc_to_epoch(&t);
}

uint32_t app_clock_epoch(void)
{
    return clock_epoch;
}

void app_clock_set(uint32_t epoch)
{
    clock_epoch = epoch;
    clock_ms_acc = 0u;
}

uint32_t app_poll_ms(void)
{
    uint8_t i = app_cfg.poll < APP_POLL_COUNT ? app_cfg.poll : 0u;
    return poll_ms_table[i];
}

uint32_t app_log_ms(void)
{
    uint8_t i = app_cfg.log_interval < APP_LOG_COUNT ? app_cfg.log_interval : 0u;
    return log_ms_table[i];
}

uint32_t app_screen_timeout_ms(void)
{
    uint8_t i = app_cfg.screen_timeout < APP_SCREEN_TIMEOUT_COUNT ? app_cfg.screen_timeout : 0u;
    return timeout_ms_table[i];
}

uint32_t app_baud_rate(void)
{
    uint8_t i = app_cfg.sensor_baud < APP_BAUD_COUNT ? app_cfg.sensor_baud : 0u;
    return baud_table[i];
}

uint8_t app_battery_percent(void)
{
    uint16_t mv = app_m.battery_mv;
    if (mv <= APP_SHUTDOWN_MV) {
        return 0u;
    }
    if (mv >= 3200u) {
        return 100u;
    }
    return (uint8_t)((uint32_t)(mv - APP_SHUTDOWN_MV) * 100u / 1200u);
}

static const char *format_ref(char *buf, int16_t value)
{
    return fmt_fixed(value, 1u, 1u, buf);
}

/* Пороги хранятся в кг/м³, показываются в выбранных единицах. */
static const char *format_alarm(char *buf, int16_t value)
{
    return fmt_density((int32_t)value * 1000, app_cfg.density_unit, 2u, buf);
}

/* ---------- сервис ---------- */

void app_toast(uint16_t str_id)
{
    toast_str = str_id;
    toast_ms = APP_TOAST_MS;
}

uint16_t app_key_repeats(void)
{
    uint16_t best = 0u;
    for (btn_id_t b = BTN_UP; b <= BTN_RIGHT; b++) {
        if (buttons_is_down(b) && buttons_repeats(b) > best) {
            best = buttons_repeats(b);
        }
    }
    return best;
}

bool app_meas_valid(void)
{
    return powered && app_m.link_ok && app_m.have_meas && app_m.error_code == 0u &&
           (app_m.status & PROTO_ST_VALID) != 0u;
}

bool app_alarm_active(void)
{
    return app_m.alarm_active;
}

bool app_is_on(void)
{
    return powered;
}

bool app_screen_on(void)
{
    return powered && screen_on;
}

uint8_t app_last_sensor_error(void)
{
    return app_m.error_code;
}

uint16_t app_sensor_status_str(uint16_t status)
{
    if ((status & PROTO_ST_SENSOR_ERR) != 0u) {
        return STR_SENSOR_FAULT;
    }
    if ((status & PROTO_ST_OUT_RANGE) != 0u) {
        return STR_OUT_RANGE;
    }
    if ((status & PROTO_ST_NO_CAL) != 0u) {
        return STR_NO_CAL;
    }
    if ((status & PROTO_ST_OVERHEAT) != 0u) {
        return STR_OVERHEAT;
    }
    if ((status & PROTO_ST_UNDERCOOL) != 0u) {
        return STR_UNDERCOOL;
    }
    if ((status & PROTO_ST_LOW_SUPPLY) != 0u) {
        return STR_LOW_SUPPLY;
    }
    if ((status & PROTO_ST_CALIBRATE) != 0u) {
        return STR_CALIBRATING;
    }
    if ((status & PROTO_ST_VALID) != 0u) {
        return STR_OK;
    }
    return STR_NO_DATA;
}

uint16_t app_warning_str(void)
{
    if (!app_m.link_ok) {
        return STR_NO_LINK_FULL;
    }
    if (!app_m.have_meas) {
        return STR_NO_DATA;
    }
    if (app_m.error_code != 0u || (app_m.status & PROTO_ST_SENSOR_ERR) != 0u) {
        return STR_SENSOR_FAULT;
    }
    if ((app_m.status & PROTO_ST_OUT_RANGE) != 0u) {
        return STR_OUT_RANGE;
    }
    if ((app_m.status & PROTO_ST_NO_CAL) != 0u) {
        return STR_NO_CAL;
    }
    if ((app_m.status & PROTO_ST_OVERHEAT) != 0u) {
        return STR_OVERHEAT;
    }
    if ((app_m.status & PROTO_ST_UNDERCOOL) != 0u) {
        return STR_UNDERCOOL;
    }
    if ((app_m.status & PROTO_ST_LOW_SUPPLY) != 0u) {
        return STR_LOW_SUPPLY;
    }
    if ((app_m.status & PROTO_ST_CALIBRATE) != 0u) {
        return STR_CALIBRATING;
    }
    if (app_m.battery_mv > APP_SHUTDOWN_MV && app_m.battery_mv <= APP_LOW_BATTERY_MV) {
        return STR_LOW_BATTERY;
    }
    return 0u;
}

/* ---------- журнал ---------- */

static void journal_add(uint8_t src, uint8_t flags)
{
    journal_entry_t e;
    e.magic = JOURNAL_MAGIC;
    e.version = JOURNAL_VERSION;
    e.flags = flags;
    e.seq = 0u;
    e.timestamp = clock_epoch;
    e.density_mkg_m3 = app_m.have_meas ? app_m.density_mkg_m3 : 0;
    e.temp_c100 = app_m.have_meas ? app_m.temp_c100 : 0;
    e.status = app_m.have_meas ? app_m.status : 0u;
    e.quality = app_m.have_meas ? app_m.quality : 0u;
    e.src = src;
    e.reserved = 0u;
    e.crc = 0u;
    for (uint8_t i = 0; i < 6u; i++) {
        e.pad[i] = 0u;
    }
    journal_append(&journal, &e);
}

uint32_t app_journal_count(void)
{
    return journal.count;
}

uint32_t app_journal_capacity(void)
{
    return journal.capacity;
}

const journal_entry_t *app_journal_at(uint32_t idx)
{
    return journal_at(&journal, idx);
}

void app_journal_clear(void)
{
    journal_clear(&journal);
    log_timer_ms = 0u;
}

/* ---------- RS-485 ---------- */

static app_sensor_result_t sensor_once(uint8_t cmd, const uint8_t *payload, uint8_t len,
                                       uint8_t *resp, uint8_t *resp_len)
{
    uint8_t req[PROTO_MAX_FRAME];
    uint8_t raw[PROTO_MAX_FRAME];
    uint8_t raw_len = 0u;
    uint8_t seq = (uint8_t)(++app_m.sensor_seq);
    uint8_t n = proto_encode(req, app_cfg.sensor_addr, cmd, seq, payload, len);
    if (n == 0u) {
        app_m.frame_err_count++;
        return APP_SENSOR_FRAME;
    }
    rs485_status_t tr = rs485_transact(req, n, raw, (uint8_t)sizeof raw, &raw_len);
    if (tr != RS485_OK || raw_len == 0u) {
        app_m.timeout_count++;
        return APP_SENSOR_TIMEOUT;
    }
    proto_frame_t f;
    proto_err_t err = proto_decode(raw, raw_len, &f);
    if (err != PROTO_ERR_OK) {
        if (err == PROTO_ERR_CRC) {
            app_m.crc_err_count++;
            return APP_SENSOR_CRC;
        }
        app_m.frame_err_count++;
        return APP_SENSOR_FRAME;
    }
    if (f.addr != app_cfg.sensor_addr || f.seq != seq) {
        app_m.frame_err_count++;
        return APP_SENSOR_FRAME;
    }
    if (f.cmd == PROTO_CMD_ERROR) {
        uint8_t orig = 0u;
        uint8_t code = 0u;
        if (proto_get_error(f.payload, f.len, &orig, &code)) {
            app_m.error_code = code;
        }
        app_m.error_count++;
        return APP_SENSOR_ERROR;
    }
    if (f.cmd != (uint8_t)(cmd | 0x80u)) {
        app_m.frame_err_count++;
        return APP_SENSOR_FRAME;
    }
    app_m.ok_count++;
    if (resp != NULL) {
        for (uint8_t i = 0; i < f.len; i++) {
            resp[i] = f.payload[i];
        }
    }
    if (resp_len != NULL) {
        *resp_len = f.len;
    }
    return APP_SENSOR_OK;
}

app_sensor_result_t app_sensor_command(uint8_t cmd, const uint8_t *payload, uint8_t len,
                                       uint8_t *resp, uint8_t *resp_len, uint8_t attempts)
{
    if (attempts == 0u) {
        attempts = 1u;
    }
    app_sensor_result_t st = APP_SENSOR_TIMEOUT;
    for (uint8_t i = 0; i < attempts; i++) {
        st = sensor_once(cmd, payload, len, resp, resp_len);
        if (st == APP_SENSOR_OK || st == APP_SENSOR_ERROR) {
            break;
        }
    }
    return st;
}

bool app_fetch_config(void)
{
    uint8_t resp[PROTO_MAX_PAYLOAD];
    uint8_t rl = 0u;
    if (app_sensor_command(PROTO_CMD_GET_CONFIG, NULL, 0u, resp, &rl, APP_SENSOR_ATTEMPTS) ==
        APP_SENSOR_OK) {
        proto_config_t c;
        if (proto_get_config(resp, rl, &c)) {
            app_cfg.cal_cfg = c;
            app_cfg.cal_cfg_valid = true;
            return true;
        }
    }
    return false;
}

bool app_fetch_info(void)
{
    uint8_t resp[PROTO_MAX_PAYLOAD];
    uint8_t rl = 0u;
    if (app_sensor_command(PROTO_CMD_GET_INFO, NULL, 0u, resp, &rl, APP_SENSOR_ATTEMPTS) ==
        APP_SENSOR_OK) {
        proto_info_t info;
        if (proto_get_info(resp, rl, &info)) {
            app_m.info = info;
            app_m.info_valid = true;
            return true;
        }
    }
    return false;
}

bool app_fetch_diag(void)
{
    uint8_t resp[PROTO_MAX_PAYLOAD];
    uint8_t rl = 0u;
    if (app_sensor_command(PROTO_CMD_GET_DIAG, NULL, 0u, resp, &rl, APP_SENSOR_ATTEMPTS) ==
        APP_SENSOR_OK) {
        proto_diag_t d;
        if (proto_get_diag(resp, rl, &d)) {
            app_m.diag = d;
            app_m.diag_valid = true;
            return true;
        }
    }
    return false;
}

bool app_send_config(const proto_config_t *cfg)
{
    uint8_t payload[40];
    proto_put_config(payload, cfg);
    return app_sensor_command(PROTO_CMD_SET_CONFIG, payload, 40u, NULL, NULL,
                              APP_SENSOR_ATTEMPTS) == APP_SENSOR_OK;
}

/* ---------- тревоги и события ---------- */

/*
 * Гистерезис тревоги: вход — по порогам (d < low || d > high), выход — только
 * когда значение вернулось в «мёртвую зону» [low + h, high - h]. Так дребезг
 * плотности у порога не даёт повторных событий журнала и писков бузера.
 * В узкой полосе (high - low <= 2h) h уменьшается до половины ширины, иначе
 * зона выхода оказалась бы пустой.
 */
static void update_alarm(void)
{
    bool was = app_m.alarm_active;
    bool active = false;
    if (app_cfg.alarm_enabled && app_meas_valid()) {
        int32_t low = (int32_t)app_cfg.alarm_low * 1000;
        int32_t high = (int32_t)app_cfg.alarm_high * 1000;
        int32_t h = APP_ALARM_HYSTERESIS_MKG;
        if (high - low <= 2 * h) {
            h = (high - low) / 2;
        }
        if (was) {
            active = app_m.density_mkg_m3 < low + h || app_m.density_mkg_m3 > high - h;
        } else {
            active = app_m.density_mkg_m3 < low || app_m.density_mkg_m3 > high;
        }
    }
    app_m.alarm_active = active;
    if (active != was) {
        if (app_cfg.recording) {
            journal_add(JOURNAL_SRC_ALARM, active ? 1u : 0u);
        }
        if (active && app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ALARM);
        }
        alarm_rebeep_ms = 0u;
    }
    if (!active) {
        alarm_rebeep_ms = 0u;
    }
}

static void poll_sensor(void)
{
    uint8_t resp[PROTO_MAX_PAYLOAD];
    uint8_t rl = 0u;
    bool was_meas_ok = app_meas_valid();
    bool was_link_ok = app_m.link_ok;
    app_sensor_result_t st =
        app_sensor_command(PROTO_CMD_GET_MEAS, NULL, 0u, resp, &rl, APP_SENSOR_ATTEMPTS);
    if (st == APP_SENSOR_OK) {
        proto_meas_t m;
        if (proto_get_meas(resp, rl, &m)) {
            app_m.density_mkg_m3 = m.density_mkg_m3;
            app_m.temp_c100 = m.temp_c100;
            app_m.status = m.status;
            app_m.raw = m.raw;
            app_m.quality = m.quality;
            app_m.have_meas = true;
            app_m.error_code = 0u;
            app_m.link_ok = true;
            app_m.fail_cycles = 0u;
        } else {
            app_m.frame_err_count++;
            app_m.fail_cycles++;
            if (app_m.fail_cycles >= APP_LINK_LOST_CYCLES) {
                app_m.link_ok = false;
            }
        }
    } else if (st == APP_SENSOR_ERROR) {
        /* Связь есть, но датчик вернул ERROR: измерение не обновляем. */
        app_m.link_ok = true;
        app_m.fail_cycles = 0u;
    } else {
        app_m.fail_cycles++;
        if (app_m.fail_cycles >= APP_LINK_LOST_CYCLES) {
            app_m.link_ok = false;
        }
    }
    bool now_meas_ok = app_meas_valid();
    bool link_lost = was_link_ok && !app_m.link_ok;
    bool lost_data = was_meas_ok && !now_meas_ok;
    if (link_lost) {
        if (app_cfg.recording) {
            journal_add(JOURNAL_SRC_ERROR, 1u);
        }
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ERROR);
        }
    } else if (lost_data) {
        if (app_cfg.recording) {
            journal_add(JOURNAL_SRC_ERROR, 0u);
        }
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ERROR);
        }
    }
    app_m.poll_age_ms = 0u;
    update_alarm();
}

void app_poll_now(void)
{
    if (!powered) {
        return;
    }
    poll_sensor();
    poll_timer_ms = 0u;
}

/* ---------- действия меню ---------- */

static void recording_changed(void)
{
    log_timer_ms = 0u;
    app_toast(app_cfg.recording ? STR_REC_ON : STR_REC_OFF);
    if (app_cfg.buzzer_enabled) {
        buzzer_beep(BUZZER_CONFIRM);
    }
}

static void recording_toggle(void)
{
    app_cfg.recording = !app_cfg.recording;
    recording_changed();
}

static void on_alarm_low_change(void)
{
    if (app_cfg.alarm_low > app_cfg.alarm_high) {
        app_cfg.alarm_low = app_cfg.alarm_high;
    }
    update_alarm();
}

static void on_alarm_high_change(void)
{
    if (app_cfg.alarm_high < app_cfg.alarm_low) {
        app_cfg.alarm_high = app_cfg.alarm_low;
    }
    update_alarm();
}

static void on_alarm_change(void)
{
    update_alarm();
}

static void on_buzzer_change(void)
{
    if (app_cfg.buzzer_enabled && app_m.alarm_active) {
        buzzer_beep(BUZZER_ALARM);
    }
}

static void on_cal_medium_change(void)
{
    app_cfg.cal_ref_d10 = app_cfg.cal_medium == 0u ? 12 : 9982;
}

static void on_poll_change(void)
{
    poll_timer_ms = 0u;
}

static void on_log_interval_change(void)
{
    log_timer_ms = 0u;
}

static void apply_sensor_settings(void)
{
    uint8_t code = app_cfg.sensor_baud_new;
    bool ok = app_sensor_command(PROTO_CMD_SET_BAUD, &code, 1u, NULL, NULL, APP_SENSOR_ATTEMPTS) ==
              APP_SENSOR_OK;
    if (ok) {
        uint8_t addr = (uint8_t)app_cfg.sensor_addr_new;
        ok = app_sensor_command(PROTO_CMD_SET_ADDR, &addr, 1u, NULL, NULL, APP_SENSOR_ATTEMPTS) ==
             APP_SENSOR_OK;
    }
    if (ok) {
        app_cfg.sensor_baud = app_cfg.sensor_baud_new;
        app_cfg.sensor_addr = (uint8_t)app_cfg.sensor_addr_new;
        app_toast(STR_APPLIED);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_CONFIRM);
        }
    } else {
        app_toast(STR_NO_RESPONSE);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ERROR);
        }
    }
}

static void journal_clear_confirmed(void)
{
    app_journal_clear();
    app_toast(STR_DONE);
}

static void action_journal_clear(void)
{
    app_confirm(STR_Q_JOURNAL_CLEAR, journal_clear_confirmed);
}

static void zero_confirmed(void)
{
    if (app_sensor_command(PROTO_CMD_ZERO, NULL, 0u, NULL, NULL, APP_SENSOR_ATTEMPTS) ==
        APP_SENSOR_OK) {
        app_fetch_config();
        app_toast(STR_DONE);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_CONFIRM);
        }
    } else {
        app_toast(STR_NO_RESPONSE);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ERROR);
        }
    }
}

static void action_zero(void)
{
    app_confirm(STR_Q_ZERO, zero_confirmed);
}

static proto_config_t factory_config(void)
{
    proto_config_t c;
    for (uint8_t i = 0; i < 8u; i++) {
        c.coeff[i] = 0;
    }
    c.zero_mkg_m3 = 0;
    c.span_x1000 = 1000;
    return c;
}

static void cal_clear_confirmed(void)
{
    proto_config_t c = factory_config();
    if (app_send_config(&c)) {
        app_cfg.cal_cfg = c;
        app_cfg.cal_cfg_valid = true;
        app_toast(STR_DONE);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_CONFIRM);
        }
    } else {
        app_toast(STR_NO_RESPONSE);
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_ERROR);
        }
    }
}

static void action_cal_clear(void)
{
    app_confirm(STR_CAL_CLEAR_Q, cal_clear_confirmed);
}

static void factory_reset_done(void)
{
    uint8_t baud = SENSOR_BAUD_DEFAULT;
    uint8_t addr = SENSOR_ADDR_DEFAULT;
    app_sensor_command(PROTO_CMD_SET_BAUD, &baud, 1u, NULL, NULL, APP_SENSOR_ATTEMPTS);
    app_sensor_command(PROTO_CMD_SET_ADDR, &addr, 1u, NULL, NULL, APP_SENSOR_ATTEMPTS);
    settings_defaults();
    apply_settings();
    poll_timer_ms = 0u;
    log_timer_ms = 0u;
    update_alarm();
    app_toast(STR_DONE);
    if (app_cfg.buzzer_enabled) {
        buzzer_beep(BUZZER_CONFIRM);
    }
}

static void action_factory_reset(void)
{
    app_confirm(STR_Q_FACTORY, factory_reset_done);
}

/* ---------- структура меню ---------- */

static const menu_item_t calib_items[] = {
    {.type = MENU_ITEM_CHOICE,
     .label = STR_CAL_MEDIUM,
     .choice = &app_cfg.cal_medium,
     .choices = medium_str_table,
     .choice_count = 2u,
     .on_change = on_cal_medium_change},
    {.type = MENU_ITEM_VALUE,
     .label = STR_CAL_REF,
     .value = &app_cfg.cal_ref_d10,
     .min = 0,
     .max = 30000,
     .step = 1,
     .format = format_ref},
    {.type = MENU_ITEM_SCREEN, .label = STR_CAL_START, .screen = &app_screen_calib},
    {.type = MENU_ITEM_SCREEN, .label = STR_CAL_DATA, .screen = &app_screen_calib_data},
    {.type = MENU_ITEM_ACTION, .label = STR_CAL_ZERO, .action = action_zero},
    {.type = MENU_ITEM_ACTION, .label = STR_CAL_CLEAR, .action = action_cal_clear},
};
static const menu_t calib_menu = {STR_CALIB, calib_items,
                                  (uint8_t)(sizeof(calib_items) / sizeof(calib_items[0]))};

static const menu_item_t journal_items[] = {
    {.type = MENU_ITEM_TOGGLE,
     .label = STR_RECORDING,
     .flag = &app_cfg.recording,
     .on_change = recording_changed},
    {.type = MENU_ITEM_SCREEN, .label = STR_JOURNAL_VIEW, .screen = &app_screen_journal_view},
    {.type = MENU_ITEM_SCREEN, .label = STR_JOURNAL_STATE, .screen = &app_screen_journal_state},
    {.type = MENU_ITEM_ACTION, .label = STR_JOURNAL_CLEAR, .action = action_journal_clear},
};
static const menu_t journal_menu = {STR_JOURNAL, journal_items,
                                    (uint8_t)(sizeof(journal_items) / sizeof(journal_items[0]))};

static const menu_item_t measure_items[] = {
    {.type = MENU_ITEM_CHOICE,
     .label = STR_POLL,
     .choice = &app_cfg.poll,
     .choices = poll_str_table,
     .choice_count = APP_POLL_COUNT,
     .on_change = on_poll_change},
    {.type = MENU_ITEM_VALUE,
     .label = STR_ALARM_LOW,
     .value = &app_cfg.alarm_low,
     .min = 0,
     .max = 3000,
     .step = 1,
     .format = format_alarm,
     .on_change = on_alarm_low_change},
    {.type = MENU_ITEM_VALUE,
     .label = STR_ALARM_HIGH,
     .value = &app_cfg.alarm_high,
     .min = 0,
     .max = 3000,
     .step = 1,
     .format = format_alarm,
     .on_change = on_alarm_high_change},
    {.type = MENU_ITEM_TOGGLE,
     .label = STR_ALARM,
     .flag = &app_cfg.alarm_enabled,
     .on_change = on_alarm_change},
    {.type = MENU_ITEM_TOGGLE,
     .label = STR_BUZZER,
     .flag = &app_cfg.buzzer_enabled,
     .on_change = on_buzzer_change},
    {.type = MENU_ITEM_CHOICE,
     .label = STR_UNITS,
     .choice = &app_cfg.density_unit,
     .choices = density_unit_str_table,
     .choice_count = 2u},
};
static const menu_t measure_menu = {STR_MEAS_SUBMENU, measure_items,
                                    (uint8_t)(sizeof(measure_items) / sizeof(measure_items[0]))};

static const menu_item_t journal_settings_items[] = {
    {.type = MENU_ITEM_CHOICE,
     .label = STR_LOG_INTERVAL,
     .choice = &app_cfg.log_interval,
     .choices = log_str_table,
     .choice_count = APP_LOG_COUNT,
     .on_change = on_log_interval_change},
};
static const menu_t journal_settings_menu = {STR_JOURNAL_SUBMENU, journal_settings_items, 1u};

static const menu_item_t sensor_items[] = {
    {.type = MENU_ITEM_VALUE,
     .label = STR_ADDRESS,
     .value = &app_cfg.sensor_addr_new,
     .min = 1,
     .max = 247,
     .step = 1},
    {.type = MENU_ITEM_CHOICE,
     .label = STR_BAUD,
     .choice = &app_cfg.sensor_baud_new,
     .choices = baud_str_table,
     .choice_count = APP_BAUD_COUNT},
    {.type = MENU_ITEM_ACTION, .label = STR_APPLY, .action = apply_sensor_settings},
};
static const menu_t sensor_menu = {STR_SENSOR_SUBMENU, sensor_items,
                                   (uint8_t)(sizeof(sensor_items) / sizeof(sensor_items[0]))};

static const menu_item_t screen_items[] = {
    {.type = MENU_ITEM_VALUE,
     .label = STR_BRIGHTNESS,
     .value = &app_cfg.brightness,
     .min = 1,
     .max = 10,
     .step = 1,
     .on_change = apply_settings},
    {.type = MENU_ITEM_CHOICE,
     .label = STR_SCREEN_TIMEOUT,
     .choice = &app_cfg.screen_timeout,
     .choices = timeout_str_table,
     .choice_count = APP_SCREEN_TIMEOUT_COUNT},
    {.type = MENU_ITEM_CHOICE,
     .label = STR_LANGUAGE,
     .choice = &app_cfg.lang,
     .choices = lang_str_table,
     .choice_count = 2u,
     .on_change = apply_settings},
};
static const menu_t screen_menu = {STR_SCREEN_SUBMENU, screen_items,
                                   (uint8_t)(sizeof(screen_items) / sizeof(screen_items[0]))};

static const menu_item_t settings_items[] = {
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_MEAS_SUBMENU,
     .icon = &icon_chart,
     .submenu = &measure_menu},
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_JOURNAL_SUBMENU,
     .icon = &icon_chart,
     .submenu = &journal_settings_menu},
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_SENSOR_SUBMENU,
     .icon = &icon_wifi,
     .submenu = &sensor_menu},
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_SCREEN_SUBMENU,
     .icon = &icon_gear,
     .submenu = &screen_menu},
    {.type = MENU_ITEM_SCREEN, .label = STR_DATETIME, .screen = &app_screen_datetime},
    {.type = MENU_ITEM_ACTION, .label = STR_FACTORY, .action = action_factory_reset},
};
static const menu_t settings_menu = {STR_SETTINGS, settings_items,
                                     (uint8_t)(sizeof(settings_items) / sizeof(settings_items[0]))};

static const menu_item_t main_items[] = {
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_JOURNAL,
     .icon = &icon_chart,
     .submenu = &journal_menu},
    {.type = MENU_ITEM_SUBMENU,
     .label = STR_SETTINGS,
     .icon = &icon_gear,
     .submenu = &settings_menu},
    {.type = MENU_ITEM_SUBMENU, .label = STR_CALIB, .icon = &icon_drop, .submenu = &calib_menu},
    {.type = MENU_ITEM_SCREEN, .label = STR_DIAG, .icon = &icon_chart, .screen = &app_screen_diag},
    {.type = MENU_ITEM_SCREEN, .label = STR_ABOUT, .icon = &icon_info, .screen = &app_screen_about},
};
static const menu_t main_menu = {STR_MENU, main_items,
                                 (uint8_t)(sizeof(main_items) / sizeof(main_items[0]))};

/* ---------- питание ---------- */

static void sleep_display(void)
{
    screen_on = false;
    toast_ms = 0u;
    idle_ms = 0u;
    display_set_power(false);
}

static void wake_display(void)
{
    screen_on = true;
    idle_ms = 0u;
    display_set_power(true);
}

static void reset_measurement_state(void)
{
    app_m.density_mkg_m3 = 0;
    app_m.temp_c100 = 0;
    app_m.status = 0u;
    app_m.raw = 0u;
    app_m.quality = 0u;
    app_m.have_meas = false;
    app_m.link_ok = true;
    app_m.fail_cycles = 0u;
    app_m.error_code = 0u;
    app_m.ok_count = 0u;
    app_m.crc_err_count = 0u;
    app_m.timeout_count = 0u;
    app_m.frame_err_count = 0u;
    app_m.error_count = 0u;
    app_m.alarm_active = false;
    app_m.poll_age_ms = 0u;
    app_m.sensor_seq = 0u;
    app_m.info_valid = false;
    app_m.diag_valid = false;
}

static void power_on(void)
{
    powered = true;
    screen_on = true;
    in_menu = false;
    home_overlay = false;
    idle_ms = 0u;
    toast_ms = 0u;
    wake_ignore = false;
    poll_timer_ms = 0u;
    log_timer_ms = 0u;
    alarm_rebeep_ms = 0u;
    low_batt_prev = false;
    menu_reset(&app_menu);
    display_set_power(true);
    reset_measurement_state();
    app_m.battery_mv = battery_read_mv();
    poll_sensor();
}

static void power_off(void)
{
    powered = false;
    screen_on = false;
    in_menu = false;
    home_overlay = false;
    toast_ms = 0u;
    wake_ignore = false;
    app_m.alarm_active = false;
    menu_reset(&app_menu);
    display_set_power(false);
}

/* ---------- ввод ---------- */

static void open_overlay(const menu_screen_t *screen)
{
    if (in_menu) {
        menu_open_screen(&app_menu, screen);
        return;
    }
    home_overlay = true;
    in_menu = true;
    menu_reset(&app_menu);
    menu_open_screen(&app_menu, screen);
}

static void handle_charge_key(void)
{
    if (app_menu.screen == &app_screen_battery) {
        app_menu.screen = NULL;
        if (home_overlay) {
            in_menu = false;
            home_overlay = false;
        }
        return;
    }
    if (app_menu.screen != NULL) {
        return;
    }
    if (in_menu) {
        menu_open_screen(&app_menu, &app_screen_battery);
    } else {
        home_overlay = true;
        in_menu = true;
        menu_reset(&app_menu);
        menu_open_screen(&app_menu, &app_screen_battery);
    }
}

void app_key(ui_key_t key)
{
    if (!powered || key == UI_KEY_NONE) {
        return;
    }
    idle_ms = 0u;
    if (key == UI_KEY_CHARGE) {
        handle_charge_key();
        return;
    }
    if (!in_menu) {
        if (key == UI_KEY_OK) {
            in_menu = true;
            home_overlay = false;
            menu_reset(&app_menu);
        } else if (key == UI_KEY_LEFT) {
            open_overlay(&app_screen_journal_view);
        } else if (key == UI_KEY_RIGHT) {
            open_overlay(&app_screen_diag);
        }
        return;
    }
    bool keep = menu_handle_key(&app_menu, key);
    if (!keep) {
        in_menu = false;
        home_overlay = false;
        menu_reset(&app_menu);
    } else if (home_overlay && app_menu.screen == NULL) {
        in_menu = false;
        home_overlay = false;
    }
}

static void handle_event(btn_event_t ev)
{
    switch (ev) {
    case BTN_EV_POWER:
        if (!powered) {
            power_on();
        } else if (!screen_on) {
            wake_display();
        } else {
            sleep_display();
        }
        break;
    case BTN_EV_POWER_HOLD:
        if (powered) {
            power_off();
        } else {
            power_on();
        }
        break;
    case BTN_EV_OK_HOLD:
        if (powered && screen_on && !in_menu) {
            recording_toggle();
        }
        break;
    case BTN_EV_UP:
        app_key(UI_KEY_UP);
        break;
    case BTN_EV_DOWN:
        app_key(UI_KEY_DOWN);
        break;
    case BTN_EV_LEFT:
        app_key(UI_KEY_LEFT);
        break;
    case BTN_EV_RIGHT:
        app_key(UI_KEY_RIGHT);
        break;
    case BTN_EV_OK:
        app_key(UI_KEY_OK);
        break;
    case BTN_EV_BACK:
        app_key(UI_KEY_BACK);
        break;
    case BTN_EV_CHARGE:
        app_key(UI_KEY_CHARGE);
        break;
    case BTN_EV_NONE:
        break;
    }
}

static void process_events(void)
{
    btn_event_t ev;
    while ((ev = buttons_pop()) != BTN_EV_NONE) {
        if (!powered) {
            if (ev == BTN_EV_POWER || ev == BTN_EV_POWER_HOLD) {
                power_on();
            }
            continue;
        }
        if (!screen_on) {
            wake_display();
            wake_ignore = true;
            continue;
        }
        if (wake_ignore) {
            if (!buttons_any_down()) {
                wake_ignore = false;
            }
            continue;
        }
        handle_event(ev);
        idle_ms = 0u;
    }
    if (wake_ignore && !buttons_any_down()) {
        wake_ignore = false;
    }
}

void app_button(btn_id_t btn, bool down)
{
    if (btn >= BTN_COUNT) {
        return;
    }
    if (powered) {
        idle_ms = 0u;
    }
    buttons_set(btn, down);
    process_events();
    if (wake_ignore && !buttons_any_down()) {
        wake_ignore = false;
    }
}

/* ---------- публичный API ---------- */

void app_init(void)
{
    settings_defaults();
    for (uint8_t i = 0; i < 8u; i++) {
        app_cfg.cal_cfg.coeff[i] = 0;
    }
    app_cfg.cal_cfg.zero_mkg_m3 = 0;
    app_cfg.cal_cfg.span_x1000 = 1000;
    app_cfg.cal_cfg_valid = false;
    journal_init(&journal, journal_storage, JOURNAL_CAPACITY);
    reset_measurement_state();
    app_m.battery_mv = 0u;
    clock_epoch = app_clock_default();
    clock_ms_acc = 0u;
    powered = false;
    screen_on = false;
    in_menu = false;
    home_overlay = false;
    idle_ms = 0u;
    toast_ms = 0u;
    wake_ignore = false;
    poll_timer_ms = 0u;
    log_timer_ms = 0u;
    alarm_rebeep_ms = 0u;
    low_batt_prev = false;
    buttons_init();
    menu_init(&app_menu, &main_menu, tr, STR_ON, STR_OFF);
    display_init();
    apply_settings();
    power_on();
    app_render();
}

void app_tick(uint32_t elapsed_ms)
{
    buttons_tick(elapsed_ms);
    process_events();

    if (toast_ms > 0u) {
        toast_ms = toast_ms > elapsed_ms ? toast_ms - elapsed_ms : 0u;
    }

    clock_ms_acc += elapsed_ms;
    if (clock_ms_acc >= 1000u) {
        clock_epoch += clock_ms_acc / 1000u;
        clock_ms_acc %= 1000u;
    }

    if (!powered) {
        return;
    }

    app_m.battery_mv = battery_read_mv();
    if (app_m.battery_mv <= APP_SHUTDOWN_MV) {
        if (app_cfg.recording) {
            journal_add(JOURNAL_SRC_ERROR, 2u);
        }
        power_off();
        return;
    }
    bool low_batt = app_m.battery_mv <= APP_LOW_BATTERY_MV;
    if (low_batt && !low_batt_prev && app_cfg.buzzer_enabled) {
        buzzer_beep(BUZZER_ERROR);
    }
    low_batt_prev = low_batt;

    app_m.poll_age_ms += elapsed_ms;
    poll_timer_ms += elapsed_ms;
    if (app_cfg.recording) {
        log_timer_ms += elapsed_ms;
    } else {
        log_timer_ms = 0u;
    }

    uint32_t poll_interval = app_poll_ms();
    uint16_t guard = 0u;
    while (poll_timer_ms >= poll_interval && guard < APP_POLL_MAX_PER_TICK) {
        poll_timer_ms -= poll_interval;
        poll_sensor();
        guard++;
    }
    if (poll_timer_ms >= poll_interval) {
        poll_timer_ms = 0u;
    }

    if (app_cfg.recording) {
        uint32_t log_interval = app_log_ms();
        uint16_t log_guard = 0u;
        while (log_timer_ms >= log_interval && log_guard < APP_LOG_MAX_PER_TICK) {
            log_timer_ms -= log_interval;
            if (app_meas_valid()) {
                journal_add(JOURNAL_SRC_INTERVAL, 0u);
            }
            log_guard++;
        }
        if (log_timer_ms >= log_interval) {
            log_timer_ms = 0u;
        }
    }

    if (app_m.alarm_active && app_cfg.buzzer_enabled) {
        alarm_rebeep_ms += elapsed_ms;
        if (alarm_rebeep_ms >= APP_ALARM_REBEEP_MS) {
            alarm_rebeep_ms %= APP_ALARM_REBEEP_MS;
            buzzer_beep(BUZZER_ALARM);
        }
    } else {
        alarm_rebeep_ms = 0u;
    }

    if (screen_on) {
        idle_ms += elapsed_ms;
        if (idle_ms >= app_screen_timeout_ms()) {
            sleep_display();
        }
    }
}

static void draw_toast(gfx_t *g)
{
    const char *msg = tr(toast_str);
    int16_t w = (int16_t)(gfx_text_width(msg, 1u) + 12);
    int16_t x = (int16_t)((GFX_WIDTH - w) / 2);
    gfx_fill_rect(g, x, 24, w, 17, GFX_OFF);
    gfx_rect(g, x, 24, w, 17, GFX_ON);
    gfx_text(g, (int16_t)(x + 6), 29, msg, 1u, GFX_ON);
}

void app_render(void)
{
    if (!powered || !screen_on) {
        gfx_clear(&gfx);
    } else if (in_menu) {
        menu_draw(&app_menu, &gfx);
    } else {
        gfx_clear(&gfx);
        app_draw_home(&gfx);
    }
    if (powered && screen_on && toast_ms > 0u) {
        draw_toast(&gfx);
    }
    display_flush(gfx.fb);
}

const gfx_t *app_gfx(void)
{
    return &gfx;
}

const menu_nav_t *app_nav(void)
{
    return &app_menu;
}

const app_settings_t *app_settings(void)
{
    return &app_cfg;
}

const app_meas_t *app_meas(void)
{
    return &app_m;
}

app_screen_id_t app_screen_id(void)
{
    if (!powered) {
        return APP_SCREEN_OFF;
    }
    if (!in_menu) {
        return APP_SCREEN_HOME;
    }
    const menu_screen_t *s = app_menu.screen;
    if (s == &app_screen_journal_view) {
        return APP_SCREEN_JOURNAL_VIEW;
    }
    if (s == &app_screen_journal_state) {
        return APP_SCREEN_JOURNAL_STATE;
    }
    if (s == &app_screen_calib) {
        return APP_SCREEN_CALIB;
    }
    if (s == &app_screen_calib_data) {
        return APP_SCREEN_CALIB_DATA;
    }
    if (s == &app_screen_diag) {
        return APP_SCREEN_DIAG;
    }
    if (s == &app_screen_about) {
        return APP_SCREEN_ABOUT;
    }
    if (s == &app_screen_confirm) {
        return APP_SCREEN_CONFIRM;
    }
    if (s == &app_screen_battery) {
        return APP_SCREEN_BATTERY;
    }
    if (s == &app_screen_datetime) {
        return APP_SCREEN_DATETIME;
    }
    return APP_SCREEN_MENU;
}
