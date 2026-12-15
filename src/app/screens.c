/* Главный экран, диагностика, батарея, «Об устройстве», данные калибровки,
 * дата/время и окно «Да/Нет». */
#include <stddef.h>

#include "../fonts/icons.h"
#include "../time/rtc.h"
#include "app_priv.h"
#include "fmt.h"
#include "i18n.h"

/* Строка по центру экрана; возвращает x начала. */
static int16_t text_center(gfx_t *g, int16_t y, const char *s, uint8_t scale)
{
    int16_t x = (int16_t)((GFX_WIDTH - gfx_text_width(s, scale)) / 2);
    gfx_text(g, x, y, s, scale, GFX_ON);
    return x;
}

/* «подпись: значение» с выравниванием значения по правому краю. */
void app_row(gfx_t *g, int16_t y, const char *label, const char *value)
{
    gfx_text(g, 2, y, label, 1u, GFX_ON);
    gfx_text(g, (int16_t)(GFX_WIDTH - 2 - gfx_text_width(value, 1u)), y, value, 1u, GFX_ON);
}

/* Текст по центру; inverted — инверсная плашка. */
static void center_tag(gfx_t *g, int16_t y, const char *s, bool inverted)
{
    int16_t w = gfx_text_width(s, 1u);
    int16_t x = (int16_t)((GFX_WIDTH - w) / 2);
    if (inverted) {
        gfx_fill_rect(g, (int16_t)(x - 1), (int16_t)(y - 1), (int16_t)(w + 2), 9, GFX_ON);
        gfx_text(g, x, y, s, 1u, GFX_OFF);
    } else {
        gfx_text(g, x, y, s, 1u, GFX_ON);
    }
}

static void format_u32(char *buf, uint32_t v)
{
    gfx_itoa((int32_t)v, buf);
}

static void format_hex2(char *buf, uint8_t v)
{
    static const char digits[] = "0123456789ABCDEF";
    buf[0] = '0';
    buf[1] = 'x';
    buf[2] = digits[(v >> 4) & 0x0Fu];
    buf[3] = digits[v & 0x0Fu];
    buf[4] = '\0';
}

static void format_voltage(char *buf, uint16_t mv, char *num)
{
    char *p = fmt_append(buf, fmt_fixed((int32_t)mv, 3u, 2u, num));
    p = fmt_append(p, " ");
    fmt_append(p, tr(STR_VOLT_UNIT));
}

static void draw_battery_small(gfx_t *g, int16_t x, int16_t y, uint8_t pct)
{
    gfx_rect(g, x, y, 10, 6, GFX_ON);
    gfx_fill_rect(g, (int16_t)(x + 10), (int16_t)(y + 2), 1, 2, GFX_ON);
    int16_t w = (int16_t)(8 * pct / 100u);
    if (w > 0) {
        gfx_fill_rect(g, (int16_t)(x + 1), (int16_t)(y + 1), w, 4, GFX_ON);
    }
}

static void draw_battery_big(gfx_t *g, uint8_t pct)
{
    gfx_rect(g, 44, 46, 36, 14, GFX_ON);
    gfx_fill_rect(g, 80, 50, 3, 6, GFX_ON);
    gfx_rect(g, 46, 48, 32, 10, GFX_ON);
    int16_t w = (int16_t)(30 * pct / 100u);
    if (w > 0) {
        gfx_fill_rect(g, 47, 49, w, 8, GFX_ON);
    }
}

/* ---------- главный экран ---------- */

static uint16_t home_warning(bool *critical)
{
    *critical = false;
    if (!app_m.link_ok) {
        *critical = true;
        return STR_NO_LINK_FULL;
    }
    if (app_m.error_code != 0u) {
        *critical = true;
        return STR_SENSOR_FAULT;
    }
    if (!app_meas_valid()) {
        *critical = true;
        if (app_m.have_meas) {
            return app_sensor_status_str(app_m.status);
        }
        return STR_NO_DATA;
    }
    if ((app_m.status & (PROTO_ST_SENSOR_ERR | PROTO_ST_OUT_RANGE)) != 0u) {
        *critical = true;
        return app_sensor_status_str(app_m.status);
    }
    if (app_m.alarm_active) {
        *critical = true;
        return app_m.density_mkg_m3 < (int32_t)app_cfg.alarm_low * 1000 ? STR_ALARM_LOW_TEXT
                                                                        : STR_ALARM_HIGH_TEXT;
    }
    uint16_t w = app_warning_str();
    if (w != 0u) {
        return w;
    }
    return 0u;
}

void app_draw_home(gfx_t *g)
{
    char buf[32];
    char num[FMT_BUF_SIZE];
    uint8_t pct = app_battery_percent();

    draw_battery_small(g, 1, 2, pct);
    fmt_percent(buf, pct);
    gfx_text(g, 14, 1, buf, 1u, GFX_ON);

    const char *link = tr(app_m.link_ok ? STR_LINK_OK_SHORT : STR_LINK_NO_SHORT);
    gfx_text(g, (int16_t)(GFX_WIDTH - 1 - gfx_text_width(link, 1u)), 1, link, 1u, GFX_ON);
    gfx_hline(g, 0, 10, GFX_WIDTH, GFX_ON);

    if (app_meas_valid()) {
        const char *density = fmt_density(app_m.density_mkg_m3, app_cfg.density_unit, 2u, num);
        const char *unit = tr(app_cfg.density_unit == FMT_DENSITY_G_CM3 ? STR_G_CM3 : STR_KG_M3);
        int16_t vw = gfx_text_width(density, 2u);
        int16_t uw = gfx_text_width(unit, 1u);
        int16_t x = (int16_t)((GFX_WIDTH - (vw + 3 + uw)) / 2);
        gfx_text(g, x, 13, density, 2u, GFX_ON);
        gfx_text(g, (int16_t)(x + vw + 3), 20, unit, 1u, GFX_ON);

        char *p = fmt_append(buf, "T ");
        p = fmt_append(p, fmt_fixed(app_m.temp_c100, 2u, 2u, num));
        p = fmt_append(p, " ");
        fmt_append(p, tr(STR_DEG_C));
        gfx_text(g, 2, 29, buf, 1u, GFX_ON);
    } else {
        text_center(g, 13, "----", 2u);
        char *p = fmt_append(buf, "T ---- ");
        fmt_append(p, tr(STR_DEG_C));
        gfx_text(g, 2, 29, buf, 1u, GFX_ON);
    }

    bool critical = false;
    uint16_t warn = home_warning(&critical);
    if (warn != 0u) {
        center_tag(g, 39, tr(warn), critical);
    }

    gfx_hline(g, 0, 48, GFX_WIDTH, GFX_ON);
    rtc_time_t t;
    rtc_from_epoch(app_clock_epoch(), &t);
    fmt_datetime(buf, t.year, t.month, t.day, t.hour, t.minute, t.second, false);
    gfx_text(g, 2, 52, buf, 1u, GFX_ON);

    if (app_cfg.recording) {
        const char *tag = tr(STR_REC_TAG);
        int16_t w = gfx_text_width(tag, 1u);
        int16_t x = (int16_t)(GFX_WIDTH - 1 - w);
        gfx_fill_rect(g, (int16_t)(x - 1), 51, (int16_t)(w + 2), 9, GFX_ON);
        gfx_text(g, x, 52, tag, 1u, GFX_OFF);
    }
}

/* ---------- «Диагностика» ---------- */

static uint8_t diag_page;
static char diag_title_buf[32];

static const char *diag_title(void)
{
    char num[2] = {(char)('1' + (char)diag_page), '\0'};
    char *p = fmt_append(diag_title_buf, tr(STR_DIAG));
    p = fmt_append(p, " ");
    p = fmt_append(p, num);
    fmt_append(p, "/3");
    return diag_title_buf;
}

static void diag_draw_link(gfx_t *g)
{
    char buf[24];
    app_row(g, 14, tr(STR_LINK), tr(app_m.link_ok ? STR_OK : STR_NO_LINK));
    format_u32(buf, app_m.ok_count);
    app_row(g, 24, tr(STR_EXCHANGES), buf);
    format_u32(buf, app_m.crc_err_count);
    app_row(g, 34, tr(STR_CRC_ERRORS), buf);
    format_u32(buf, app_m.timeout_count);
    app_row(g, 44, tr(STR_TIMEOUTS), buf);
    if (app_m.error_code != 0u) {
        format_hex2(buf, app_m.error_code);
    } else {
        buf[0] = '-';
        buf[1] = '\0';
    }
    app_row(g, 54, tr(STR_ERROR), buf);
}

static void diag_draw_signal(gfx_t *g)
{
    char buf[24];
    char num[FMT_BUF_SIZE];
    if (app_m.have_meas) {
        fmt_percent(buf, app_m.quality);
    } else {
        buf[0] = '-';
        buf[1] = '-';
        buf[2] = '-';
        buf[3] = '\0';
    }
    app_row(g, 14, tr(STR_QUALITY), buf);
    if (app_m.have_meas) {
        format_u32(buf, app_m.raw);
    } else {
        buf[0] = '-';
        buf[1] = '-';
        buf[2] = '-';
        buf[3] = '\0';
    }
    app_row(g, 24, tr(STR_RAW), buf);
    if (app_m.diag_valid) {
        char *p = fmt_append(buf, fmt_fixed(app_m.diag.temp_mcu_c100, 2u, 1u, num));
        p = fmt_append(p, " ");
        fmt_append(p, tr(STR_DEG_C));
    } else {
        buf[0] = '-';
        buf[1] = '-';
        buf[2] = '-';
        buf[3] = '\0';
    }
    app_row(g, 34, tr(STR_MCU_TEMP), buf);
    format_voltage(buf, app_m.battery_mv, num);
    app_row(g, 44, tr(STR_VOLTAGE), buf);
    fmt_percent(buf, app_battery_percent());
    app_row(g, 54, tr(STR_CHARGE), buf);
}

static void diag_draw_sensor(gfx_t *g)
{
    char buf[24];
    char num[FMT_BUF_SIZE];
    const char *status = "---";
    if (!app_m.link_ok) {
        status = tr(STR_NO_LINK);
    } else if (app_m.have_meas) {
        status = tr(app_sensor_status_str(app_m.status));
    }
    app_row(g, 14, tr(STR_STATUS), status);
    app_row(g, 24, tr(STR_SERIAL), app_m.info_valid ? app_m.info.serial : "---");
    if (app_m.info_valid) {
        fmt_version(buf, app_m.info.fw);
    } else {
        buf[0] = '-';
        buf[1] = '-';
        buf[2] = '-';
        buf[3] = '\0';
    }
    app_row(g, 34, tr(STR_FW), buf);
    gfx_itoa((int32_t)app_cfg.sensor_addr, num);
    app_row(g, 44, tr(STR_ADDRESS), num);
    gfx_itoa((int32_t)app_baud_rate(), num);
    app_row(g, 54, tr(STR_SPEED), num);
}

static void diag_draw(gfx_t *g)
{
    switch (diag_page) {
    case 0u:
        diag_draw_link(g);
        break;
    case 1u:
        diag_draw_signal(g);
        break;
    default:
        diag_draw_sensor(g);
        break;
    }
}

static bool diag_key(ui_key_t key)
{
    switch (key) {
    case UI_KEY_LEFT:
        diag_page = (uint8_t)(diag_page == 0u ? 2u : diag_page - 1u);
        app_fetch_diag();
        return true;
    case UI_KEY_RIGHT:
        diag_page = (uint8_t)((diag_page + 1u) % 3u);
        app_fetch_diag();
        return true;
    case UI_KEY_BACK:
    case UI_KEY_OK:
        return false;
    case UI_KEY_UP:
    case UI_KEY_DOWN:
    case UI_KEY_CHARGE:
    case UI_KEY_NONE:
        break;
    }
    return true;
}

static void diag_open(void)
{
    diag_page = 0u;
    app_fetch_diag();
    app_fetch_info();
}

const menu_screen_t app_screen_diag = {diag_title, diag_draw, diag_key, diag_open};

/* ---------- «Об устройстве» ---------- */

static const char *about_title(void)
{
    return tr(STR_ABOUT);
}

static void about_draw(gfx_t *g)
{
    char buf[32];
    gfx_text(g, 2, 14, tr(STR_DEVICE), 1u, GFX_ON);
    char *p = fmt_append(buf, tr(STR_VERSION));
    p = fmt_append(p, " ");
    fmt_append(p, APP_VERSION);
    gfx_text(g, 2, 23, buf, 1u, GFX_ON);
    gfx_text(g, 2, 32, tr(STR_MCU), 1u, GFX_ON);
    gfx_text(g, 2, 41, tr(STR_DISPLAY), 1u, GFX_ON);
    gfx_text(g, 2, 50, tr(STR_RANGE), 1u, GFX_ON);
    gfx_icon(g, 118, 54, &icon_info, GFX_ON);
}

static bool close_on_back_or_ok(ui_key_t key)
{
    return key != UI_KEY_BACK && key != UI_KEY_OK;
}

const menu_screen_t app_screen_about = {about_title, about_draw, close_on_back_or_ok, NULL};

/* ---------- «Батарея» ---------- */

static const char *battery_title(void)
{
    return tr(STR_BATTERY);
}

static void battery_draw(gfx_t *g)
{
    char buf[24];
    char num[FMT_BUF_SIZE];
    format_voltage(buf, app_m.battery_mv, num);
    app_row(g, 14, tr(STR_VOLTAGE), buf);
    fmt_percent(buf, app_battery_percent());
    app_row(g, 24, tr(STR_CHARGE), buf);
    if (app_m.battery_mv <= 2200u) {
        center_tag(g, 34, tr(STR_LOW_BATTERY), true);
    }
    draw_battery_big(g, app_battery_percent());
}

const menu_screen_t app_screen_battery = {battery_title, battery_draw, close_on_back_or_ok, NULL};

/* ---------- «Данные калибровки» ---------- */

static const char *calib_data_title(void)
{
    return tr(STR_CAL_DATA_TITLE);
}

static void calib_data_open(void)
{
    app_fetch_config();
}

static void calib_data_draw(gfx_t *g)
{
    if (!app_cfg.cal_cfg_valid) {
        text_center(g, 30, tr(STR_NO_CAL_DATA), 1u);
        return;
    }
    char buf[32];
    char num[FMT_BUF_SIZE];
    char *p = fmt_append(buf, fmt_fixed(app_cfg.cal_cfg.zero_mkg_m3, 3u, 2u, num));
    p = fmt_append(p, " ");
    fmt_append(p, tr(STR_KG_M3));
    app_row(g, 14, tr(STR_ZERO), buf);
    app_row(g, 24, tr(STR_SPAN), fmt_fixed(app_cfg.cal_cfg.span_x1000, 3u, 4u, num));
    app_row(g, 34, tr(STR_CAL_MEDIUM), tr(app_cfg.cal_medium == 0u ? STR_AIR : STR_WATER));
    /* Единица уже есть в подписи «Эталон, кг/м³» — значение без неё, иначе не помещается. */
    app_row(g, 44, tr(STR_CAL_REF), fmt_fixed(app_cfg.cal_ref_d10, 1u, 1u, num));
}

const menu_screen_t app_screen_calib_data = {calib_data_title, calib_data_draw, close_on_back_or_ok,
                                             calib_data_open};

/* ---------- «Дата и время» ---------- */

static rtc_time_t dt_edit;
static uint8_t dt_field;

static void dt_open(void)
{
    rtc_from_epoch(app_clock_epoch(), &dt_edit);
    dt_field = 0u;
}

static uint8_t dt_dim(void)
{
    return rtc_days_in_month(dt_edit.year, dt_edit.month);
}

static void dt_fix_day(void)
{
    uint8_t dim = dt_dim();
    if (dt_edit.day > dim) {
        dt_edit.day = dim;
    }
    if (dt_edit.day < 1u) {
        dt_edit.day = 1u;
    }
}

static void dt_adjust(int8_t delta)
{
    int16_t v;
    switch (dt_field) {
    case 0u: /* день */
        v = (int16_t)(dt_edit.day + delta);
        if (v < 1) {
            v = dt_dim();
        }
        if (v > dt_dim()) {
            v = 1;
        }
        dt_edit.day = (uint8_t)v;
        break;
    case 1u: /* месяц */
        v = (int16_t)(dt_edit.month + delta);
        if (v < 1) {
            v = 12;
        }
        if (v > 12) {
            v = 1;
        }
        dt_edit.month = (uint8_t)v;
        dt_fix_day();
        break;
    case 2u: /* год */
        v = (int16_t)(dt_edit.year + delta);
        if (v < 2000) {
            v = 2099;
        }
        if (v > 2099) {
            v = 2000;
        }
        dt_edit.year = (uint16_t)v;
        dt_fix_day();
        break;
    case 3u: /* часы */
        v = (int16_t)(dt_edit.hour + delta);
        if (v < 0) {
            v = 23;
        }
        if (v > 23) {
            v = 0;
        }
        dt_edit.hour = (uint8_t)v;
        break;
    default: /* минуты */
        v = (int16_t)(dt_edit.minute + delta);
        if (v < 0) {
            v = 59;
        }
        if (v > 59) {
            v = 0;
        }
        dt_edit.minute = (uint8_t)v;
        break;
    }
}

static const char *datetime_title(void)
{
    return tr(STR_DATETIME_TITLE);
}

static void datetime_draw(gfx_t *g)
{
    char buf[FMT_DT_BUF_SIZE];
    fmt_datetime(buf, dt_edit.year, dt_edit.month, dt_edit.day, dt_edit.hour, dt_edit.minute,
                 dt_edit.second, false);
    gfx_text(g, 2, 20, buf, 1u, GFX_ON);
    static const uint8_t start[5] = {0u, 3u, 6u, 11u, 14u};
    static const uint8_t len[5] = {2u, 2u, 4u, 2u, 2u};
    int16_t x = (int16_t)(2 + start[dt_field] * 6);
    gfx_fill_rect(g, x, 18, (int16_t)(len[dt_field] * 6), 9, GFX_INVERT);
    gfx_text(g, 2, 38, tr(STR_HINT_FIELD), 1u, GFX_ON);
    gfx_text(g, 2, 47, tr(STR_HINT_EDIT), 1u, GFX_ON);
    gfx_text(g, 2, 56, tr(STR_HINT_SAVE), 1u, GFX_ON);
}

static bool datetime_key(ui_key_t key)
{
    switch (key) {
    case UI_KEY_LEFT:
        dt_field = (uint8_t)(dt_field == 0u ? 4u : dt_field - 1u);
        return true;
    case UI_KEY_RIGHT:
        dt_field = (uint8_t)((dt_field + 1u) % 5u);
        return true;
    case UI_KEY_UP:
        dt_adjust(1);
        return true;
    case UI_KEY_DOWN:
        dt_adjust(-1);
        return true;
    case UI_KEY_OK:
        dt_edit.second = 0u;
        if (rtc_is_valid(&dt_edit)) {
            app_clock_set(rtc_to_epoch(&dt_edit));
            app_toast(STR_SAVED);
        }
        return false;
    case UI_KEY_BACK:
        app_toast(STR_CANCELLED);
        return false;
    case UI_KEY_CHARGE:
    case UI_KEY_NONE:
        break;
    }
    return true;
}

const menu_screen_t app_screen_datetime = {datetime_title, datetime_draw, datetime_key, dt_open};

/* ---------- окно «Да/Нет» ---------- */

static uint16_t confirm_question;
static void (*confirm_yes)(void);
static bool confirm_sel_yes;

void app_confirm(uint16_t question, void (*on_yes)(void))
{
    confirm_question = question;
    confirm_yes = on_yes;
    menu_open_screen(&app_menu, &app_screen_confirm);
}

static const char *confirm_title(void)
{
    return tr(STR_CONFIRM);
}

static void confirm_open(void)
{
    confirm_sel_yes = false; /* по умолчанию «Нет» — случайное ОК ничего не сломает */
}

static void confirm_button(gfx_t *g, int16_t x, const char *label, bool selected)
{
    const int16_t w = 44;
    const int16_t y = 38;
    gfx_rect(g, x, y, w, 15, GFX_ON);
    gfx_text(g, (int16_t)(x + (w - gfx_text_width(label, 1u)) / 2), (int16_t)(y + 4), label, 1u,
             GFX_ON);
    if (selected) {
        gfx_fill_rect(g, (int16_t)(x + 1), (int16_t)(y + 1), (int16_t)(w - 2), 13, GFX_INVERT);
    }
}

static void confirm_draw(gfx_t *g)
{
    text_center(g, 20, tr(confirm_question), 1u);
    confirm_button(g, 14, tr(STR_NO), !confirm_sel_yes);
    confirm_button(g, 70, tr(STR_YES), confirm_sel_yes);
}

static bool confirm_key(ui_key_t key)
{
    switch (key) {
    case UI_KEY_UP:
    case UI_KEY_DOWN:
    case UI_KEY_LEFT:
    case UI_KEY_RIGHT:
        confirm_sel_yes = !confirm_sel_yes;
        return true;
    case UI_KEY_OK:
        if (confirm_sel_yes && confirm_yes != NULL) {
            confirm_yes();
        }
        return false;
    case UI_KEY_BACK:
        return false;
    case UI_KEY_CHARGE:
    case UI_KEY_NONE:
        break;
    }
    return true;
}

const menu_screen_t app_screen_confirm = {confirm_title, confirm_draw, confirm_key, confirm_open};
