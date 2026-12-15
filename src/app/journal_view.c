/* Экраны журнала: список записей, карточка записи и состояние журнала. */
#include <stddef.h>

#include "../time/rtc.h"
#include "app_priv.h"
#include "fmt.h"
#include "i18n.h"

#define JOURNAL_VISIBLE_ROWS 5u

static uint32_t view_snapshot;
static uint32_t view_sel; /* 0 — самая новая запись */
static uint32_t view_scroll;
static bool view_detail;
static uint32_t view_detail_idx; /* абсолютный индекс: 0 — самая старая */

static char *put2(char *p, uint8_t v)
{
    *p++ = (char)('0' + (char)((v / 10u) % 10u));
    *p++ = (char)('0' + (char)(v % 10u));
    return p;
}

static void fix_scroll(void)
{
    if (view_sel < view_scroll) {
        view_scroll = view_sel;
    } else if (view_sel >= view_scroll + JOURNAL_VISIBLE_ROWS) {
        view_scroll = view_sel - JOURNAL_VISIBLE_ROWS + 1u;
    }
}

static void format_short_dt(char *buf, uint32_t timestamp)
{
    rtc_time_t t;
    rtc_from_epoch(timestamp, &t);
    char *p = buf;
    p = put2(p, t.day);
    *p++ = '.';
    p = put2(p, t.month);
    *p++ = ' ';
    p = put2(p, t.hour);
    *p++ = ':';
    p = put2(p, t.minute);
    *p = '\0';
}

static uint16_t source_str(uint8_t src)
{
    switch (src) {
    case JOURNAL_SRC_INTERVAL:
        return STR_SRC_INTERVAL;
    case JOURNAL_SRC_ALARM:
        return STR_SRC_ALARM;
    case JOURNAL_SRC_ERROR:
        return STR_SRC_ERROR;
    default:
        return STR_SRC_MANUAL;
    }
}

static char source_char(uint8_t src)
{
    switch (src) {
    case JOURNAL_SRC_ALARM:
        return '!';
    case JOURNAL_SRC_ERROR:
        return 'E';
    case JOURNAL_SRC_MANUAL:
        return 'M';
    default:
        return ' ';
    }
}

static const char *record_title(uint32_t idx)
{
    static char buf[32];
    const journal_entry_t *e = app_journal_at(idx);
    char *p = fmt_append(buf, tr(STR_RECORD));
    p = fmt_append(p, " ");
    if (e != NULL) {
        char num[FMT_BUF_SIZE];
        gfx_itoa((int32_t)e->seq, num);
        p = fmt_append(p, num);
    }
    return buf;
}

static const char *journal_view_title(void)
{
    static char buf[32];
    if (view_detail) {
        return record_title(view_detail_idx);
    }
    if (view_snapshot == 0u) {
        return tr(STR_JOURNAL);
    }
    char num[FMT_BUF_SIZE];
    char *p = fmt_append(buf, tr(STR_JOURNAL));
    p = fmt_append(p, " ");
    gfx_itoa((int32_t)(view_sel + 1u), num);
    p = fmt_append(p, num);
    p = fmt_append(p, "/");
    gfx_itoa((int32_t)view_snapshot, num);
    fmt_append(p, num);
    return buf;
}

static void journal_view_open(void)
{
    view_snapshot = app_journal_count();
    view_sel = 0u;
    view_scroll = 0u;
    view_detail = false;
    view_detail_idx = 0u;
}

static void draw_list(gfx_t *g)
{
    if (view_snapshot == 0u) {
        int16_t w = gfx_text_width(tr(STR_EMPTY), 1u);
        gfx_text(g, (int16_t)((GFX_WIDTH - w) / 2), 30, tr(STR_EMPTY), 1u, GFX_ON);
        return;
    }
    char dt[16];
    char num[FMT_BUF_SIZE];
    for (uint32_t row = 0; row < JOURNAL_VISIBLE_ROWS; row++) {
        uint32_t from_newest = view_scroll + row;
        if (from_newest >= view_snapshot) {
            break;
        }
        uint32_t idx = view_snapshot - 1u - from_newest;
        const journal_entry_t *e = app_journal_at(idx);
        if (e == NULL) {
            break;
        }
        int16_t y = (int16_t)(14 + row * 10u);
        char src = source_char(e->src);
        if (src != ' ') {
            char one[2] = {src, '\0'};
            gfx_text(g, 1, y, one, 1u, GFX_ON);
        }
        format_short_dt(dt, e->timestamp);
        gfx_text(g, 8, y, dt, 1u, GFX_ON);
        const char *val;
        if ((e->status & PROTO_ST_VALID) != 0u) {
            val = fmt_density(e->density_mkg_m3, app_cfg.density_unit, 1u, num);
        } else {
            val = "---";
        }
        gfx_text(g, (int16_t)(GFX_WIDTH - 2 - gfx_text_width(val, 1u)), y, val, 1u, GFX_ON);
        if (from_newest == view_sel) {
            gfx_fill_rect(g, 0, (int16_t)(y - 1), GFX_WIDTH, 10, GFX_INVERT);
        }
    }
}

static void draw_detail(gfx_t *g)
{
    const journal_entry_t *e = app_journal_at(view_detail_idx);
    if (e == NULL) {
        return;
    }
    char buf[32];
    char num[FMT_BUF_SIZE];
    rtc_time_t t;
    rtc_from_epoch(e->timestamp, &t);
    fmt_datetime(buf, t.year, t.month, t.day, t.hour, t.minute, t.second, true);
    gfx_text(g, 2, 14, buf, 1u, GFX_ON);

    app_row(g, 24, tr(STR_DENSITY), fmt_density(e->density_mkg_m3, app_cfg.density_unit, 2u, num));
    char *p = fmt_append(buf, fmt_fixed(e->temp_c100, 2u, 2u, num));
    p = fmt_append(p, " ");
    fmt_append(p, tr(STR_DEG_C));
    app_row(g, 34, tr(STR_TEMP), buf);

    p = fmt_append(buf, fmt_fixed((int32_t)e->quality, 0u, 0u, num));
    p = fmt_append(p, "% ");
    fmt_append(p, tr(source_str(e->src)));
    app_row(g, 44, tr(STR_QUALITY), buf);

    app_row(g, 54, tr(STR_STATUS), tr(app_sensor_status_str(e->status)));
}

static void journal_view_draw(gfx_t *g)
{
    if (view_detail) {
        draw_detail(g);
    } else {
        draw_list(g);
    }
}

static void navigate(int8_t delta)
{
    if (delta < 0) {
        if (view_sel > 0u) {
            view_sel--;
        }
    } else {
        if (view_sel + 1u < view_snapshot) {
            view_sel++;
        }
    }
    fix_scroll();
    view_detail_idx = view_snapshot - 1u - view_sel;
}

static bool journal_view_key(ui_key_t key)
{
    if (view_detail) {
        switch (key) {
        case UI_KEY_LEFT:
        case UI_KEY_UP:
            navigate(-1);
            return true;
        case UI_KEY_RIGHT:
        case UI_KEY_DOWN:
            navigate(1);
            return true;
        case UI_KEY_OK:
        case UI_KEY_BACK:
            view_detail = false;
            return true;
        case UI_KEY_CHARGE:
        case UI_KEY_NONE:
            break;
        }
        return true;
    }
    switch (key) {
    case UI_KEY_UP:
        if (view_snapshot > 0u) {
            navigate(-1);
        }
        return true;
    case UI_KEY_DOWN:
        if (view_snapshot > 0u) {
            navigate(1);
        }
        return true;
    case UI_KEY_OK:
    case UI_KEY_RIGHT:
        if (view_snapshot > 0u) {
            view_detail = true;
            view_detail_idx = view_snapshot - 1u - view_sel;
        }
        return true;
    case UI_KEY_BACK:
    case UI_KEY_LEFT:
        return false;
    case UI_KEY_CHARGE:
    case UI_KEY_NONE:
        break;
    }
    return true;
}

const menu_screen_t app_screen_journal_view = {journal_view_title, journal_view_draw,
                                               journal_view_key, journal_view_open};

/* ---------- состояние журнала ---------- */

static bool journal_state_key(ui_key_t key)
{
    return key != UI_KEY_BACK && key != UI_KEY_OK;
}

static const char *journal_state_title(void)
{
    return tr(STR_JOURNAL_STATUS_TITLE);
}

static void journal_state_draw(gfx_t *g)
{
    char buf[32];
    char num[FMT_BUF_SIZE];
    gfx_itoa((int32_t)app_journal_count(), num);
    app_row(g, 14, tr(STR_RECORDS), num);
    gfx_itoa((int32_t)app_journal_capacity(), num);
    app_row(g, 24, tr(STR_CAPACITY), num);
    app_row(g, 34, tr(STR_RECORDING), tr(app_settings()->recording ? STR_ON : STR_OFF));
    char *p = fmt_append(buf, fmt_fixed((int32_t)(app_log_ms() / 1000u), 0u, 0u, num));
    p = fmt_append(p, " ");
    fmt_append(p, tr(STR_SEC));
    app_row(g, 44, tr(STR_INTERVAL), buf);

    uint32_t count = app_journal_count();
    if (count > 0u) {
        const journal_entry_t *e = app_journal_at(count - 1u);
        if (e != NULL) {
            format_short_dt(buf, e->timestamp);
            app_row(g, 54, tr(STR_LAST_RECORD), buf);
            return;
        }
    }
    app_row(g, 54, tr(STR_LAST_RECORD), "---");
}

const menu_screen_t app_screen_journal_state = {journal_state_title, journal_state_draw,
                                                journal_state_key, NULL};
