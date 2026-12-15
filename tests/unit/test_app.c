#include <string.h>

#include "../../src/app/app.h"
#include "../../src/app/app_priv.h"
#include "../../src/app/fmt.h"
#include "../../src/app/i18n.h"
#include "../../src/hal/buzzer.h"
#include "../../src/measure/sensor_sim.h"
#include "../../src/time/rtc.h"
#include "display_mock.h"
#include "hal_mock.h"
#include "tt.h"

/* Короткое нажатие физической кнопки. */
static void click(btn_id_t b)
{
    app_button(b, true);
    app_button(b, false);
    app_render();
}

static void hold_btn(btn_id_t b, uint32_t ms)
{
    app_button(b, true);
    app_tick(ms);
    app_button(b, false);
    app_render();
}

/* Плотность в мкг/м³ (кг/м³ × 1000) и сразу опрос датчика. */
static void set_density_mkg(int32_t mkg_m3)
{
    sensor_sim_set_density(mkg_m3);
    app_poll_now();
}

static void start(void)
{
    sensor_sim_reset();
    hal_mock_reset();
    strings_set_lang(LANG_RU);
    app_init();
}

static void open_settings(void)
{
    click(BTN_OK);   /* меню */
    click(BTN_DOWN); /* Настройки */
    click(BTN_OK);
}

static void open_screen_settings(void)
{
    open_settings();
    click(BTN_DOWN); /* Журнал */
    click(BTN_DOWN); /* Датчик */
    click(BTN_DOWN); /* Экран */
    click(BTN_OK);
}

static void open_calib(void)
{
    click(BTN_OK);
    click(BTN_DOWN);
    click(BTN_DOWN);
    click(BTN_OK);
}

static void start_calib_wizard(void)
{
    open_calib();
    click(BTN_DOWN); /* Эталон */
    click(BTN_DOWN); /* Выполнить */
    click(BTN_OK);
}

TT_TEST(app_starts_on_home_with_density_and_temperature)
{
    start();
    TT_ASSERT(display_mock.initialized);
    TT_ASSERT(display_mock.powered);
    TT_ASSERT(app_is_on());
    TT_ASSERT(app_screen_on());
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
    TT_ASSERT(app_meas_valid());
    TT_ASSERT_EQ(app_meas()->density_mkg_m3, 1007000);
    TT_ASSERT_EQ(app_meas()->temp_c100, 2500);
    TT_ASSERT_EQ(app_meas()->status, PROTO_ST_VALID);
    TT_ASSERT(memcmp(display_mock.ram, app_gfx()->fb, 1024) == 0);
}

TT_TEST(app_ok_opens_menu_and_back_returns_home)
{
    start();
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
    TT_ASSERT_STR(menu_title(app_nav()), "Меню");
    click(BTN_OK); /* Журнал */
    TT_ASSERT_STR(menu_title(app_nav()), "Журнал");
    click(BTN_BACK);
    TT_ASSERT_STR(menu_title(app_nav()), "Меню");
    click(BTN_BACK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
    click(BTN_BACK); /* на главном экране «назад» ничего не делает */
    TT_ASSERT(app_is_on());
}

TT_TEST(app_home_shortcuts_no_and_charge)
{
    start();
    click(BTN_LEFT);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_JOURNAL_VIEW);
    TT_ASSERT_STR(menu_title(app_nav()), "Журнал");
    click(BTN_BACK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);

    click(BTN_RIGHT);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_DIAG);
    TT_ASSERT_STR(menu_title(app_nav()), "Диагностика 1/3");
    click(BTN_RIGHT);
    TT_ASSERT_STR(menu_title(app_nav()), "Диагностика 2/3");
    click(BTN_LEFT);
    TT_ASSERT_STR(menu_title(app_nav()), "Диагностика 1/3");
    click(BTN_BACK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);

    click(BTN_CHARGE);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_BATTERY);
    TT_ASSERT_STR(menu_title(app_nav()), "Батарея");
    click(BTN_CHARGE);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
}

TT_TEST(app_power_hold_and_display_sleep)
{
    start();
    hold_btn(BTN_POWER, BUTTONS_HOLD_MS);
    TT_ASSERT(!app_is_on());
    TT_ASSERT(!display_mock.powered);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_OFF);
    click(BTN_OK); /* выключенный прибор кнопки не слышит */
    TT_ASSERT(!app_is_on());
    hold_btn(BTN_POWER, BUTTONS_HOLD_MS);
    TT_ASSERT(app_is_on());
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);

    click(BTN_POWER); /* короткое питание гасит экран, прибор остаётся включён */
    TT_ASSERT(app_is_on());
    TT_ASSERT(!app_screen_on());
    TT_ASSERT(!display_mock.powered);
    click(BTN_OK); /* пробуждение; нажатие поглощается */
    TT_ASSERT(app_screen_on());
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
}

TT_TEST(app_brightness_maps_to_contrast)
{
    start();
    TT_ASSERT_EQ(display_mock.contrast, 8 * 25 + 5);
    open_screen_settings();
    click(BTN_OK); /* правка «Яркость» */
    click(BTN_UP);
    click(BTN_UP);
    click(BTN_UP);
    click(BTN_OK);
    TT_ASSERT_EQ(app_settings()->brightness, 10);
    TT_ASSERT_EQ(display_mock.contrast, 255);
}

TT_TEST(app_language_switch)
{
    start();
    open_screen_settings();
    click(BTN_DOWN); /* Таймаут */
    click(BTN_DOWN); /* Язык */
    click(BTN_OK);
    TT_ASSERT_EQ(app_settings()->lang, LANG_EN);
    TT_ASSERT_STR(menu_title(app_nav()), "Display");
    click(BTN_OK);
    TT_ASSERT_EQ(app_settings()->lang, LANG_RU);
    TT_ASSERT_STR(menu_title(app_nav()), "Экран");
}

TT_TEST(app_poll_schedule_and_link_loss)
{
    start();
    uint32_t ok_before = app_meas()->ok_count;
    app_tick(9000);
    TT_ASSERT_EQ(app_meas()->ok_count, ok_before);
    app_tick(1000);
    TT_ASSERT_EQ(app_meas()->ok_count, ok_before + 1);

    sensor_sim_set_link_fault(SENSOR_LINK_TIMEOUT);
    uint32_t timeouts_before = app_meas()->timeout_count;
    app_tick(10000);
    TT_ASSERT_EQ(app_meas()->fail_cycles, 1u);
    TT_ASSERT(app_meas()->link_ok);
    app_tick(10000);
    TT_ASSERT_EQ(app_meas()->fail_cycles, 2u);
    TT_ASSERT(app_meas()->link_ok);
    app_tick(10000);
    TT_ASSERT_EQ(app_meas()->fail_cycles, 3u);
    TT_ASSERT(!app_meas()->link_ok);
    TT_ASSERT(!app_meas_valid());
    TT_ASSERT_EQ(app_meas()->timeout_count, timeouts_before + 9u);

    sensor_sim_set_link_fault(SENSOR_LINK_OK);
    app_tick(10000);
    TT_ASSERT(app_meas()->link_ok);
    TT_ASSERT_EQ(app_meas()->fail_cycles, 0u);
    TT_ASSERT(app_meas_valid());
}

TT_TEST(app_crc_failures_counted)
{
    start();
    sensor_sim_set_link_fault(SENSOR_LINK_BAD_CRC);
    app_tick(10000);
    TT_ASSERT_EQ(app_meas()->crc_err_count, 3u);
    TT_ASSERT_EQ(app_meas()->fail_cycles, 1u);
    TT_ASSERT(app_meas()->link_ok);
    sensor_sim_set_link_fault(SENSOR_LINK_OK);
    app_poll_now();
    TT_ASSERT_EQ(app_meas()->fail_cycles, 0u);
    TT_ASSERT(app_meas_valid());
}

TT_TEST(app_sensor_error_reply_invalidates_data)
{
    start();
    sensor_sim_set_link_fault(SENSOR_LINK_ERROR_REPLY);
    app_poll_now();
    TT_ASSERT(app_meas()->link_ok);
    TT_ASSERT_EQ(app_meas()->error_count, 1u);
    TT_ASSERT_EQ(app_meas()->error_code, PROTO_ERRC_SENSOR);
    TT_ASSERT(!app_meas_valid());
    TT_ASSERT_EQ(app_warning_str(), STR_SENSOR_FAULT);
    sensor_sim_set_link_fault(SENSOR_LINK_OK);
    app_poll_now();
    TT_ASSERT_EQ(app_meas()->error_code, 0u);
    TT_ASSERT(app_meas_valid());
}

TT_TEST(app_sensor_status_warnings)
{
    start();
    sensor_sim_set_fault(SENSOR_FAULT_NO_CAL);
    app_poll_now();
    TT_ASSERT(app_meas_valid());
    TT_ASSERT((app_meas()->status & PROTO_ST_NO_CAL) != 0u);
    TT_ASSERT_EQ(app_warning_str(), STR_NO_CAL);

    sensor_sim_set_fault(SENSOR_FAULT_OUT_RANGE);
    app_poll_now();
    TT_ASSERT(!app_meas_valid());
    TT_ASSERT((app_meas()->status & PROTO_ST_OUT_RANGE) != 0u);
    TT_ASSERT_EQ(app_warning_str(), STR_OUT_RANGE);

    sensor_sim_set_fault(SENSOR_FAULT_NONE);
    app_poll_now();
    TT_ASSERT(app_meas_valid());
    TT_ASSERT_EQ(app_warning_str(), 0u);
}

TT_TEST(app_battery_warning_and_shutdown)
{
    start();
    hal_mock_set_battery(2100);
    app_tick(0);
    TT_ASSERT_EQ(app_meas()->battery_mv, 2100u);
    TT_ASSERT_EQ(app_battery_percent(), 8u);
    TT_ASSERT_EQ(app_warning_str(), STR_LOW_BATTERY);

    hal_mock_set_battery(1900);
    app_tick(0);
    TT_ASSERT(!app_is_on());
    TT_ASSERT(!display_mock.powered);

    hal_mock_set_battery(3000);
    click(BTN_POWER);
    TT_ASSERT(app_is_on());
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
}

TT_TEST(app_screen_timeout_wakes_on_key)
{
    start();
    TT_ASSERT_EQ(app_screen_timeout_ms(), 60000u);
    app_tick(59999);
    TT_ASSERT(app_screen_on());
    app_tick(1);
    TT_ASSERT(!app_screen_on());
    TT_ASSERT(app_is_on());
    TT_ASSERT(!display_mock.powered);
    click(BTN_DOWN); /* пробуждение, событие не уходит в меню */
    TT_ASSERT(app_screen_on());
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
}

TT_TEST(app_recording_and_interval_journal)
{
    start();
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    TT_ASSERT(app_settings()->recording);
    app_tick(10000);
    TT_ASSERT_EQ(app_journal_count(), 1u);
    app_tick(10000);
    TT_ASSERT_EQ(app_journal_count(), 2u);
    const journal_entry_t *e = app_journal_at(0u);
    TT_ASSERT(e != NULL);
    TT_ASSERT_EQ(e->src, JOURNAL_SRC_INTERVAL);
    TT_ASSERT_EQ(e->density_mkg_m3, 1007000);
    TT_ASSERT_EQ(e->temp_c100, 2500);
    TT_ASSERT((e->status & PROTO_ST_VALID) != 0u);
    TT_ASSERT(journal_entry_valid(e));
}

TT_TEST(app_alarm_records_events_and_beeps)
{
    start();
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    TT_ASSERT(app_settings()->recording);
    uint32_t beeps = hal_mock_beep_count();
    sensor_sim_set_density(1200000); /* 1200 кг/м³ > 1100 */
    app_poll_now();
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);
    TT_ASSERT_EQ(app_journal_at(0u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(0u)->flags, 1u);
    TT_ASSERT(hal_mock_beep_count() > beeps);
    TT_ASSERT_EQ(hal_mock_last_beep(), BUZZER_ALARM);

    sensor_sim_set_density(1000000);
    app_poll_now();
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
    TT_ASSERT_EQ(app_journal_at(1u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(1u)->flags, 0u);
}

TT_TEST(app_alarm_low_hysteresis_holds_and_releases)
{
    start();
    sensor_sim_set_data_error(false);
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    TT_ASSERT(app_settings()->recording);

    set_density_mkg(895000); /* ниже low = 900 кг/м³ */
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    /* Мёртвая зона 900...905: тревога держится, событий нет. */
    set_density_mkg(900000);
    TT_ASSERT(app_alarm_active());
    set_density_mkg(902000);
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    set_density_mkg(905000); /* low + h — выход */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
    TT_ASSERT_EQ(app_journal_at(1u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(1u)->flags, 0u);

    set_density_mkg(900000); /* ровно low после снятия — не входит */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
}

TT_TEST(app_alarm_high_hysteresis_holds_and_releases)
{
    start();
    sensor_sim_set_data_error(false);
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    TT_ASSERT(app_settings()->recording);

    set_density_mkg(1105000); /* выше high = 1100 кг/м³ */
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    /* Мёртвая зона 1095...1100: тревога держится, событий нет. */
    set_density_mkg(1100000);
    TT_ASSERT(app_alarm_active());
    set_density_mkg(1097000);
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    set_density_mkg(1095000); /* high - h — выход */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
    TT_ASSERT_EQ(app_journal_at(1u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(1u)->flags, 0u);

    set_density_mkg(1100000); /* ровно high после снятия — не входит */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
}

TT_TEST(app_alarm_narrow_band_clamps_exit_zone)
{
    start();
    sensor_sim_set_data_error(false);
    app_cfg.alarm_low = 1000;
    app_cfg.alarm_high = 1005; /* ширина 5000 мкг = 2h, h уменьшается до 2500 */
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);

    set_density_mkg(1006000); /* выше high */
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    set_density_mkg(1003000); /* выше середины — держим */
    TT_ASSERT(app_alarm_active());
    set_density_mkg(1002499); /* ±1 мкг около середины — держим */
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    set_density_mkg(1002500); /* ровно середина полосы (low + h) — выход */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
}

TT_TEST(app_alarm_disable_clears_active_alarm)
{
    start();
    sensor_sim_set_data_error(false);
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    set_density_mkg(1200000);
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    app_cfg.alarm_enabled = false;
    app_poll_now();
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
    TT_ASSERT_EQ(app_journal_at(1u)->flags, 0u);

    app_cfg.alarm_enabled = true;
    app_poll_now(); /* плотность всё ещё 1200 — тревога возвращается */
    TT_ASSERT(app_alarm_active());

    /* Невалидное измерение снимает тревогу сразу, без мёртвой зоны. */
    sensor_sim_set_link_fault(SENSOR_LINK_TIMEOUT);
    for (uint8_t i = 0; i < 3u; i++) {
        app_poll_now();
    }
    TT_ASSERT(!app_meas_valid());
    TT_ASSERT(!app_alarm_active());
}

TT_TEST(app_alarm_entry_and_exit_boundaries)
{
    start();
    sensor_sim_set_data_error(false);
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);

    /* Нижний порог: ровно low — не тревога, на 1 мкг ниже — тревога. */
    set_density_mkg(900000);
    TT_ASSERT(!app_alarm_active());
    set_density_mkg(899999);
    TT_ASSERT(app_alarm_active());
    /* Выход: low + h - 1 держит, ровно low + h снимает. */
    set_density_mkg(904999);
    TT_ASSERT(app_alarm_active());
    set_density_mkg(905000);
    TT_ASSERT(!app_alarm_active());

    /* Верхний порог: ровно high — не тревога, на 1 мкг выше — тревога. */
    set_density_mkg(1100000);
    TT_ASSERT(!app_alarm_active());
    set_density_mkg(1100001);
    TT_ASSERT(app_alarm_active());
    /* Выход: high - h + 1 держит, ровно high - h снимает. */
    set_density_mkg(1095001);
    TT_ASSERT(app_alarm_active());
    set_density_mkg(1095000);
    TT_ASSERT(!app_alarm_active());
}

TT_TEST(app_alarm_journal_no_events_inside_dead_zone)
{
    start();
    sensor_sim_set_data_error(false);
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    TT_ASSERT_EQ(app_journal_count(), 0u);

    set_density_mkg(1000000);
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 0u);

    set_density_mkg(895000); /* вход */
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);
    TT_ASSERT_EQ(app_journal_at(0u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(0u)->flags, 1u);

    /* Колебания в полосах удержания (low...low+h и high-h...high) событий не пишут. */
    set_density_mkg(902000);
    TT_ASSERT(app_alarm_active());
    set_density_mkg(1097000);
    TT_ASSERT(app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 1u);

    set_density_mkg(1095000); /* выход */
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
    TT_ASSERT_EQ(app_journal_at(1u)->src, JOURNAL_SRC_ALARM);
    TT_ASSERT_EQ(app_journal_at(1u)->flags, 0u);

    /* Внутри зоны после снятия новых событий нет. */
    set_density_mkg(1000000);
    set_density_mkg(1090000);
    TT_ASSERT(!app_alarm_active());
    TT_ASSERT_EQ(app_journal_count(), 2u);
}

TT_TEST(app_journal_clear_needs_confirm)
{
    start();
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    app_tick(10000);
    TT_ASSERT_EQ(app_journal_count(), 1u);

    click(BTN_OK); /* меню → Журнал */
    click(BTN_OK);
    click(BTN_DOWN); /* Просмотр */
    click(BTN_DOWN); /* Состояние */
    click(BTN_DOWN); /* Очистить */
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CONFIRM);
    click(BTN_OK); /* по умолчанию «Нет» */
    TT_ASSERT_EQ(app_journal_count(), 1u);
    click(BTN_OK);
    click(BTN_DOWN); /* «Да» */
    click(BTN_OK);
    TT_ASSERT_EQ(app_journal_count(), 0u);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
}

TT_TEST(app_journal_view_list_and_detail)
{
    start();
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    app_tick(10000);
    app_tick(10000);
    TT_ASSERT_EQ(app_journal_count(), 2u);
    click(BTN_LEFT);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_JOURNAL_VIEW);
    TT_ASSERT_STR(menu_title(app_nav()), "Журнал 1/2");
    click(BTN_OK);
    TT_ASSERT_STR(menu_title(app_nav()), "Запись 2");
    click(BTN_DOWN);
    TT_ASSERT_STR(menu_title(app_nav()), "Запись 1");
    click(BTN_BACK); /* назад к списку */
    TT_ASSERT_STR(menu_title(app_nav()), "Журнал 2/2");
    click(BTN_BACK); /* закрыть журнал */
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
}

TT_TEST(app_calibration_air_and_water)
{
    start();
    sensor_sim_set_density(1200); /* 1.200 кг/м³ — воздух */
    app_poll_now();
    start_calib_wizard();
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CALIB);
    TT_ASSERT_STR(menu_title(app_nav()), "Калибровка");
    click(BTN_OK); /* CAL_START + CAL_STOP */
    TT_ASSERT_STR(menu_title(app_nav()), "Результат");
    TT_ASSERT(app_settings()->cal_cfg_valid);
    TT_ASSERT_EQ(app_settings()->cal_cfg.zero_mkg_m3, 2006);
    TT_ASSERT_EQ(app_settings()->cal_cfg.span_x1000, 1000);
    click(BTN_OK); /* готово */
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);

    click(BTN_UP); /* Эталон */
    click(BTN_UP); /* Среда */
    click(BTN_OK); /* Воздух → Вода */
    TT_ASSERT_EQ(app_settings()->cal_medium, 1u);
    TT_ASSERT_EQ(app_settings()->cal_ref_d10, 9982);
    sensor_sim_set_density(998200);
    app_poll_now();
    click(BTN_DOWN);
    click(BTN_DOWN);
    click(BTN_OK); /* мастер */
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CALIB);
    click(BTN_OK);
    TT_ASSERT_STR(menu_title(app_nav()), "Результат");
    TT_ASSERT_EQ(app_settings()->cal_cfg.zero_mkg_m3, 2000);
    TT_ASSERT_EQ(app_settings()->cal_cfg.span_x1000, 995);
    click(BTN_OK);

    sensor_sim_set_density(1000000); /* 1000.000 кг/м³ — проверка */
    app_poll_now();
    int32_t err = app_meas()->density_mkg_m3 - 1000000;
    TT_ASSERT(err >= -100 && err <= 100);
}

TT_TEST(app_calibration_refuses_no_link)
{
    start();
    sensor_sim_set_link_fault(SENSOR_LINK_TIMEOUT);
    for (int i = 0; i < 3; i++) {
        app_tick(10000);
    }
    TT_ASSERT(!app_meas()->link_ok);
    start_calib_wizard();
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CALIB);
    click(BTN_OK);
    TT_ASSERT_STR(menu_title(app_nav()), "Ошибка калибровки");
    click(BTN_OK); /* повторить → снова экран готовности */
    TT_ASSERT_STR(menu_title(app_nav()), "Калибровка");
    click(BTN_BACK); /* отмена */
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
}

TT_TEST(app_sensor_address_apply)
{
    start();
    open_settings();
    click(BTN_DOWN); /* Журнал */
    click(BTN_DOWN); /* Датчик */
    click(BTN_OK);
    TT_ASSERT_STR(menu_title(app_nav()), "Датчик");
    click(BTN_OK); /* правка адреса */
    click(BTN_UP); /* 1 → 2 */
    click(BTN_OK); /* выйти из правки */
    TT_ASSERT_EQ(app_settings()->sensor_addr_new, 2);
    click(BTN_DOWN); /* Скорость */
    click(BTN_DOWN); /* Применить */
    click(BTN_OK);
    TT_ASSERT_EQ(app_settings()->sensor_addr, 2u);
    TT_ASSERT_EQ(sensor_sim_address(), 2u);
    app_poll_now();
    TT_ASSERT(app_meas()->link_ok);
    TT_ASSERT(app_meas_valid());
}

TT_TEST(app_datetime_edit_saves_clock)
{
    rtc_time_t t = {.year = 2026, .month = 1, .day = 1, .hour = 0, .minute = 0, .second = 0};
    rtc_time_t want = {.year = 2026, .month = 1, .day = 2, .hour = 1, .minute = 0, .second = 0};
    start();
    app_clock_set(rtc_to_epoch(&t));
    open_settings();
    click(BTN_DOWN); /* Журнал */
    click(BTN_DOWN); /* Датчик */
    click(BTN_DOWN); /* Экран */
    click(BTN_DOWN); /* Дата/время */
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_DATETIME);
    TT_ASSERT_STR(menu_title(app_nav()), "Дата и время");
    click(BTN_UP);    /* день 1 → 2 */
    click(BTN_RIGHT); /* месяц */
    click(BTN_RIGHT); /* год */
    click(BTN_RIGHT); /* часы */
    click(BTN_UP);    /* 00 → 01 */
    click(BTN_OK);    /* сохранить */
    TT_ASSERT_EQ(app_clock_epoch(), rtc_to_epoch(&want));
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_MENU);
}

TT_TEST(app_units_switch_home_thresholds_and_back)
{
    char saved[1024];
    char buf[FMT_BUF_SIZE];
    start();
    sensor_sim_set_data_error(false);
    app_poll_now();
    app_render();
    memcpy(saved, app_gfx()->fb, sizeof(saved));

    open_settings();
    click(BTN_OK); /* Измерение */
    const menu_t *m = menu_current(app_nav());
    TT_ASSERT(m != NULL);
    TT_ASSERT_EQ(m->items[m->count - 1u].label, STR_UNITS);
    for (uint8_t i = 0; i + 1u < m->count; i++) {
        click(BTN_DOWN);
    }
    click(BTN_OK); /* кг/м³ → г/см³ */
    TT_ASSERT_EQ(app_settings()->density_unit, FMT_DENSITY_G_CM3);
    TT_ASSERT_STR(m->items[1].format(buf, 900), "0.900");
    TT_ASSERT_STR(m->items[2].format(buf, 1100), "1.100");

    click(BTN_BACK); /* Настройки */
    click(BTN_BACK); /* Меню */
    click(BTN_BACK); /* Главный экран */
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_HOME);
    TT_ASSERT(memcmp(saved, app_gfx()->fb, sizeof(saved)) != 0);

    open_settings();
    click(BTN_OK); /* Измерение */
    for (uint8_t i = 0; i + 1u < m->count; i++) {
        click(BTN_DOWN);
    }
    click(BTN_OK); /* обратно кг/м³ */
    TT_ASSERT_EQ(app_settings()->density_unit, FMT_DENSITY_KG_M3);
    TT_ASSERT_STR(m->items[1].format(buf, 900), "900.00");
}

TT_TEST(app_factory_reset_resets_density_units)
{
    start();
    open_settings();
    click(BTN_OK); /* Измерение */
    const menu_t *m = menu_current(app_nav());
    for (uint8_t i = 0; i + 1u < m->count; i++) {
        click(BTN_DOWN);
    }
    click(BTN_OK); /* г/см³ */
    TT_ASSERT_EQ(app_settings()->density_unit, FMT_DENSITY_G_CM3);

    click(BTN_BACK); /* Настройки */
    for (uint8_t i = 0; i < 5u; i++) {
        click(BTN_DOWN); /* Сброс настр. */
    }
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CONFIRM);
    click(BTN_DOWN); /* «Да» */
    click(BTN_OK);
    TT_ASSERT_EQ(app_settings()->density_unit, FMT_DENSITY_KG_M3);
}

TT_TEST(app_factory_reset_keeps_journal)
{
    start();
    hold_btn(BTN_OK, BUTTONS_OK_HOLD_MS);
    app_tick(10000);
    TT_ASSERT_EQ(app_journal_count(), 1u);
    open_settings();
    click(BTN_DOWN); /* Журнал */
    click(BTN_DOWN); /* Датчик */
    click(BTN_DOWN); /* Экран */
    click(BTN_DOWN); /* Дата/время */
    click(BTN_DOWN); /* Сброс настр. */
    click(BTN_OK);
    TT_ASSERT_EQ(app_screen_id(), APP_SCREEN_CONFIRM);
    click(BTN_DOWN); /* «Да» */
    click(BTN_OK);
    TT_ASSERT_EQ(app_journal_count(), 1u);
    TT_ASSERT(!app_settings()->recording);
    TT_ASSERT_EQ(app_settings()->brightness, 8);
    TT_ASSERT_EQ(app_settings()->poll, 4u);
    TT_ASSERT_EQ(app_settings()->sensor_addr, 1u);
    TT_ASSERT_EQ(sensor_sim_address(), 1u);
    TT_ASSERT_EQ(app_settings()->sensor_baud, SENSOR_BAUD_DEFAULT);
    TT_ASSERT_EQ(sensor_sim_baud(), SENSOR_BAUD_DEFAULT);
}
