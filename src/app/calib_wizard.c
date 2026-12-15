/*
 * Мастер калибровки датчика плотности.
 *
 * Пользователь выбирает среду (воздух/вода) и эталон в меню «Калибровка», затем
 * открывает мастер: прибор показывает текущее измерение и по ОК отправляет датчику
 * CAL_START(medium, reference) и CAL_STOP, после чего показывает новые ноль и наклон.
 * Калибровка хранится в датчике; головное устройство только командует и отображает.
 */
#include <stddef.h>

#include "../hal/buzzer.h"
#include "app_priv.h"
#include "fmt.h"
#include "i18n.h"

typedef enum {
    CAL_PHASE_READY = 0,
    CAL_PHASE_RESULT,
    CAL_PHASE_ERROR,
} cal_phase_t;

static cal_phase_t phase;
static uint16_t error_str;
static bool result_cfg_valid;
static int32_t result_zero_mkg;

static void put_i32(uint8_t *p, int32_t v)
{
    uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)(u & 0xFFu);
    p[1] = (uint8_t)((u >> 8) & 0xFFu);
    p[2] = (uint8_t)((u >> 16) & 0xFFu);
    p[3] = (uint8_t)(u >> 24);
}

static int32_t get_i32(const uint8_t *p)
{
    uint32_t u =
        (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    return (int32_t)u;
}

static const char *wizard_title(void)
{
    if (phase == CAL_PHASE_READY) {
        return tr(STR_CALIB);
    }
    if (phase == CAL_PHASE_ERROR) {
        return tr(STR_CAL_FAIL);
    }
    return tr(STR_RESULT);
}

static void wizard_open(void)
{
    phase = CAL_PHASE_READY;
    error_str = 0u;
    result_cfg_valid = false;
    result_zero_mkg = 0;
}

static void draw_ready(gfx_t *g)
{
    char buf[32];
    char num[FMT_BUF_SIZE];
    app_row(g, 14, tr(STR_CAL_MEDIUM), tr(app_cfg.cal_medium == 0u ? STR_AIR : STR_WATER));
    app_row(g, 24, tr(STR_CAL_REF), fmt_fixed(app_cfg.cal_ref_d10, 1u, 1u, num));
    if (app_meas_valid()) {
        char *p = fmt_append(buf, fmt_fixed(app_m.density_mkg_m3, 3u, 2u, num));
        p = fmt_append(p, " ");
        fmt_append(p, tr(STR_KG_M3));
        app_row(g, 34, tr(STR_MEASURED), buf);
        fmt_percent(buf, app_m.quality);
        app_row(g, 44, tr(STR_QUALITY), buf);
        int16_t w = gfx_text_width(tr(STR_HINT_CAPTURE), 1u);
        gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 54, tr(STR_HINT_CAPTURE), 1u, GFX_ON);
    } else {
        app_row(g, 34, tr(STR_MEASURED), "----");
        app_row(g, 44, tr(STR_QUALITY), "---");
        uint16_t w = app_warning_str();
        if (w == 0u) {
            w = STR_NO_DATA;
        }
        int16_t tw = gfx_text_width(tr(w), 1u);
        int16_t x = (int16_t)((GFX_WIDTH - tw) / 2);
        gfx_fill_rect(g, (int16_t)(x - 1), 53, (int16_t)(tw + 2), 9, GFX_ON);
        gfx_text(g, x, 54, tr(w), 1u, GFX_OFF);
    }
}

static void draw_result(gfx_t *g)
{
    char buf[32];
    char num[FMT_BUF_SIZE];
    int32_t zero = result_cfg_valid ? app_cfg.cal_cfg.zero_mkg_m3 : result_zero_mkg;
    char *p = fmt_append(buf, fmt_fixed(zero, 3u, 2u, num));
    p = fmt_append(p, " ");
    fmt_append(p, tr(STR_KG_M3));
    app_row(g, 14, tr(STR_NEW_ZERO), buf);
    if (result_cfg_valid) {
        app_row(g, 24, tr(STR_NEW_SPAN), fmt_fixed(app_cfg.cal_cfg.span_x1000, 3u, 4u, num));
    } else {
        app_row(g, 24, tr(STR_NEW_SPAN), "---");
    }
    app_row(g, 34, tr(STR_CAL_MEDIUM), tr(app_cfg.cal_medium == 0u ? STR_AIR : STR_WATER));
    int16_t w = gfx_text_width(tr(STR_HINT_DONE), 1u);
    gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 54, tr(STR_HINT_DONE), 1u, GFX_ON);
}

static void draw_error(gfx_t *g)
{
    int16_t w = gfx_text_width(tr(error_str), 1u);
    gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 20, tr(error_str), 1u, GFX_ON);
    w = gfx_text_width(tr(STR_HINT_RETRY), 1u);
    gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 40, tr(STR_HINT_RETRY), 1u, GFX_ON);
    w = gfx_text_width(tr(STR_HINT_CANCEL), 1u);
    gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 52, tr(STR_HINT_CANCEL), 1u, GFX_ON);
}

static void wizard_draw(gfx_t *g)
{
    if (phase == CAL_PHASE_READY) {
        draw_ready(g);
    } else if (phase == CAL_PHASE_RESULT) {
        draw_result(g);
    } else {
        draw_error(g);
    }
}

static void wizard_error(uint16_t str)
{
    phase = CAL_PHASE_ERROR;
    error_str = str;
    if (app_cfg.buzzer_enabled) {
        buzzer_beep(BUZZER_ERROR);
    }
}

static void run_calibration(void)
{
    if (!app_meas_valid()) {
        uint16_t w = app_warning_str();
        wizard_error(w == 0u ? STR_NO_DATA : w);
        return;
    }
    uint8_t payload[5];
    payload[0] = app_cfg.cal_medium;
    put_i32(payload + 1, (int32_t)app_cfg.cal_ref_d10 * 100);
    app_sensor_result_t st = app_sensor_command(PROTO_CMD_CAL_START, payload, 5u, NULL, NULL, 3u);
    if (st != APP_SENSOR_OK) {
        wizard_error(st == APP_SENSOR_ERROR ? STR_CAL_FAIL : STR_NO_RESPONSE);
        return;
    }
    uint8_t resp[PROTO_MAX_PAYLOAD];
    uint8_t rl = 0u;
    st = app_sensor_command(PROTO_CMD_CAL_STOP, NULL, 0u, resp, &rl, 3u);
    if (st == APP_SENSOR_OK && rl == 4u) {
        result_zero_mkg = get_i32(resp);
        result_cfg_valid = app_fetch_config();
        app_poll_now();
        phase = CAL_PHASE_RESULT;
        if (app_cfg.buzzer_enabled) {
            buzzer_beep(BUZZER_CONFIRM);
        }
    } else {
        wizard_error(st == APP_SENSOR_ERROR ? STR_CAL_FAIL : STR_NO_RESPONSE);
    }
}

static bool wizard_key(ui_key_t key)
{
    if (phase == CAL_PHASE_READY) {
        if (key == UI_KEY_OK) {
            run_calibration();
            return true;
        }
        if (key == UI_KEY_BACK) {
            app_toast(STR_CANCELLED);
            return false;
        }
        return true;
    }
    if (phase == CAL_PHASE_RESULT) {
        if (key == UI_KEY_OK) {
            app_toast(STR_SAVED);
            return false;
        }
        if (key == UI_KEY_BACK) {
            return false;
        }
        return true;
    }
    if (key == UI_KEY_OK) {
        phase = CAL_PHASE_READY;
        return true;
    }
    if (key == UI_KEY_BACK) {
        app_toast(STR_CANCELLED);
        return false;
    }
    return true;
}

const menu_screen_t app_screen_calib = {wizard_title, wizard_draw, wizard_key, wizard_open};
