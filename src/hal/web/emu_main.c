/*
 * Точка входа WebAssembly. Экспортирует API для web/emulator.js.
 * Собирается только clang --target=wasm32 (см. Makefile, цель wasm).
 */
#include "../../app/app.h"
#include "../../app/app_priv.h"
#include "../../app/fmt.h"
#include "../../app/i18n.h"
#include "../../measure/sensor_sim.h"
#include "battery_web.h"
#include "buzzer_web.h"
#include "display_web.h"
#include "emu_api.h"

#define EMU_EXPORT(name) __attribute__((export_name(#name)))

EMU_EXPORT(emu_init) void emu_init(void)
{
    sensor_sim_reset();
    battery_sim_reset();
    buzzer_web_reset();
    app_init();
}

EMU_EXPORT(emu_button) void emu_button(uint32_t btn, uint32_t down)
{
    if (btn >= BTN_COUNT) {
        return;
    }
    app_button((btn_id_t)btn, down != 0u);
    app_render();
}

EMU_EXPORT(emu_key) void emu_key(int32_t key)
{
    if (key < UI_KEY_NONE || key > UI_KEY_CHARGE) {
        return;
    }
    app_key((ui_key_t)key);
    app_render();
}

EMU_EXPORT(emu_tick) void emu_tick(uint32_t elapsed_ms)
{
    app_tick(elapsed_ms);
    app_render();
}

EMU_EXPORT(emu_render) void emu_render(void)
{
    app_render();
}

/* ---------- дисплей ---------- */

EMU_EXPORT(emu_display_ram) const uint8_t *emu_display_ram(void)
{
    return display_web_ram();
}

EMU_EXPORT(emu_contrast) uint32_t emu_contrast(void)
{
    return display_web_contrast();
}

EMU_EXPORT(emu_inverted) uint32_t emu_inverted(void)
{
    return display_web_inverted() ? 1u : 0u;
}

EMU_EXPORT(emu_powered) uint32_t emu_powered(void)
{
    return display_web_powered() ? 1u : 0u;
}

EMU_EXPORT(emu_flush_count) uint32_t emu_flush_count(void)
{
    return display_web_flush_count();
}

/* ---------- состояние прибора ---------- */

EMU_EXPORT(emu_is_on) uint32_t emu_is_on(void)
{
    return app_is_on() ? 1u : 0u;
}

EMU_EXPORT(emu_screen_on) uint32_t emu_screen_on(void)
{
    return app_screen_on() ? 1u : 0u;
}

EMU_EXPORT(emu_screen_id) uint32_t emu_screen_id(void)
{
    return (uint32_t)app_screen_id();
}

EMU_EXPORT(emu_menu_depth) uint32_t emu_menu_depth(void)
{
    return app_nav()->depth;
}

EMU_EXPORT(emu_selected) uint32_t emu_selected(void)
{
    return menu_selected(app_nav());
}

EMU_EXPORT(emu_editing) uint32_t emu_editing(void)
{
    return app_nav()->editing ? 1u : 0u;
}

EMU_EXPORT(emu_title) const char *emu_title(void)
{
    return menu_title(app_nav());
}

EMU_EXPORT(emu_brightness) int32_t emu_brightness(void)
{
    return app_settings()->brightness;
}

EMU_EXPORT(emu_lang) uint32_t emu_lang(void)
{
    return app_settings()->lang;
}

/* ---------- измерение и связь ---------- */

EMU_EXPORT(emu_density_mkg_m3) int32_t emu_density_mkg_m3(void)
{
    return app_meas()->density_mkg_m3;
}

EMU_EXPORT(emu_density_text) const char *emu_density_text(void)
{
    static char buf[FMT_BUF_SIZE];
    return fmt_density(app_meas()->density_mkg_m3, app_settings()->density_unit, 2u, buf);
}

EMU_EXPORT(emu_density_unit) uint32_t emu_density_unit(void)
{
    return app_settings()->density_unit;
}

EMU_EXPORT(emu_density_unit_text) const char *emu_density_unit_text(void)
{
    return tr(app_settings()->density_unit == FMT_DENSITY_G_CM3 ? STR_G_CM3 : STR_KG_M3);
}

EMU_EXPORT(emu_format_density) const char *emu_format_density(int32_t mkg_m3, uint32_t frac_kg)
{
    static char buf[FMT_BUF_SIZE];
    uint8_t frac = frac_kg > 3u ? 3u : (uint8_t)frac_kg;
    return fmt_density(mkg_m3, app_settings()->density_unit, frac, buf);
}

EMU_EXPORT(emu_temp_c100) int32_t emu_temp_c100(void)
{
    return app_meas()->temp_c100;
}

EMU_EXPORT(emu_status) uint32_t emu_status(void)
{
    return (uint32_t)app_meas()->status;
}

EMU_EXPORT(emu_raw) uint32_t emu_raw(void)
{
    return app_meas()->raw;
}

EMU_EXPORT(emu_quality) uint32_t emu_quality(void)
{
    return app_meas()->quality;
}

EMU_EXPORT(emu_link_ok) uint32_t emu_link_ok(void)
{
    return app_meas()->link_ok ? 1u : 0u;
}

EMU_EXPORT(emu_meas_valid) uint32_t emu_meas_valid(void)
{
    return app_meas_valid() ? 1u : 0u;
}

EMU_EXPORT(emu_have_meas) uint32_t emu_have_meas(void)
{
    return app_meas()->have_meas ? 1u : 0u;
}

EMU_EXPORT(emu_fail_cycles) uint32_t emu_fail_cycles(void)
{
    return app_meas()->fail_cycles;
}

EMU_EXPORT(emu_error_code) uint32_t emu_error_code(void)
{
    return app_meas()->error_code;
}

EMU_EXPORT(emu_ok_count) uint32_t emu_ok_count(void)
{
    return app_meas()->ok_count;
}

EMU_EXPORT(emu_crc_err_count) uint32_t emu_crc_err_count(void)
{
    return app_meas()->crc_err_count;
}

EMU_EXPORT(emu_timeout_count) uint32_t emu_timeout_count(void)
{
    return app_meas()->timeout_count;
}

EMU_EXPORT(emu_frame_err_count) uint32_t emu_frame_err_count(void)
{
    return app_meas()->frame_err_count;
}

EMU_EXPORT(emu_error_count) uint32_t emu_error_count(void)
{
    return app_meas()->error_count;
}

EMU_EXPORT(emu_battery_mv) uint32_t emu_battery_mv(void)
{
    return app_meas()->battery_mv;
}

EMU_EXPORT(emu_battery_percent) uint32_t emu_battery_percent(void)
{
    return app_battery_percent();
}

EMU_EXPORT(emu_alarm_active) uint32_t emu_alarm_active(void)
{
    return app_alarm_active() ? 1u : 0u;
}

EMU_EXPORT(emu_recording) uint32_t emu_recording(void)
{
    return app_settings()->recording ? 1u : 0u;
}

EMU_EXPORT(emu_sensor_addr) uint32_t emu_sensor_addr(void)
{
    return app_settings()->sensor_addr;
}

EMU_EXPORT(emu_sensor_addr_new) uint32_t emu_sensor_addr_new(void)
{
    return (uint32_t)app_settings()->sensor_addr_new;
}

EMU_EXPORT(emu_sensor_baud) uint32_t emu_sensor_baud(void)
{
    return app_settings()->sensor_baud;
}

EMU_EXPORT(emu_sensor_baud_new) uint32_t emu_sensor_baud_new(void)
{
    return app_settings()->sensor_baud_new;
}

EMU_EXPORT(emu_poll_ms) uint32_t emu_poll_ms(void)
{
    return app_poll_ms();
}

EMU_EXPORT(emu_log_ms) uint32_t emu_log_ms(void)
{
    return app_log_ms();
}

EMU_EXPORT(emu_screen_timeout_ms) uint32_t emu_screen_timeout_ms(void)
{
    return app_screen_timeout_ms();
}

EMU_EXPORT(emu_alarm_low) int32_t emu_alarm_low(void)
{
    return app_settings()->alarm_low;
}

EMU_EXPORT(emu_alarm_high) int32_t emu_alarm_high(void)
{
    return app_settings()->alarm_high;
}

EMU_EXPORT(emu_alarm_enabled) uint32_t emu_alarm_enabled(void)
{
    return app_settings()->alarm_enabled ? 1u : 0u;
}

EMU_EXPORT(emu_cal_medium) uint32_t emu_cal_medium(void)
{
    return app_settings()->cal_medium;
}

EMU_EXPORT(emu_cal_ref_d10) int32_t emu_cal_ref_d10(void)
{
    return app_settings()->cal_ref_d10;
}

EMU_EXPORT(emu_cal_zero_mkg_m3) int32_t emu_cal_zero_mkg_m3(void)
{
    return app_settings()->cal_cfg.zero_mkg_m3;
}

EMU_EXPORT(emu_cal_span_x1000) int32_t emu_cal_span_x1000(void)
{
    return app_settings()->cal_cfg.span_x1000;
}

EMU_EXPORT(emu_cal_cfg_valid) uint32_t emu_cal_cfg_valid(void)
{
    return app_settings()->cal_cfg_valid ? 1u : 0u;
}

EMU_EXPORT(emu_sensor_serial) const char *emu_sensor_serial(void)
{
    return app_meas()->info_valid ? app_meas()->info.serial : "";
}

EMU_EXPORT(emu_sensor_fw) uint32_t emu_sensor_fw(void)
{
    return app_meas()->info.fw;
}

EMU_EXPORT(emu_sensor_hw) uint32_t emu_sensor_hw(void)
{
    return app_meas()->info.hw;
}

EMU_EXPORT(emu_info_valid) uint32_t emu_info_valid(void)
{
    return app_meas()->info_valid ? 1u : 0u;
}

EMU_EXPORT(emu_clock_epoch) uint32_t emu_clock_epoch(void)
{
    return app_clock_epoch();
}

EMU_EXPORT(emu_clock_set) void emu_clock_set(uint32_t epoch)
{
    app_clock_set(epoch);
}

EMU_EXPORT(emu_warning_text) const char *emu_warning_text(void)
{
    uint16_t id = app_warning_str();
    return id != 0u ? tr(id) : "";
}

EMU_EXPORT(emu_status_text) const char *emu_status_text(void)
{
    if (!app_meas()->link_ok) {
        return tr(STR_NO_LINK);
    }
    if (!app_meas()->have_meas) {
        return "---";
    }
    return tr(app_sensor_status_str(app_meas()->status));
}

EMU_EXPORT(emu_baud_rate) uint32_t emu_baud_rate(void)
{
    return app_baud_rate();
}

/* ---------- журнал ---------- */

EMU_EXPORT(emu_journal_count) uint32_t emu_journal_count(void)
{
    return app_journal_count();
}

EMU_EXPORT(emu_journal_capacity) uint32_t emu_journal_capacity(void)
{
    return app_journal_capacity();
}

EMU_EXPORT(emu_journal_entry) const uint8_t *emu_journal_entry(uint32_t idx)
{
    const journal_entry_t *e = app_journal_at(idx);
    return e != 0 ? (const uint8_t *)e : 0;
}

EMU_EXPORT(emu_journal_clear) void emu_journal_clear(void)
{
    app_journal_clear();
}

/* ---------- имитация датчика, батареи и канала ---------- */

EMU_EXPORT(emu_sim_set_density) void emu_sim_set_density(int32_t mkg_m3)
{
    sensor_sim_set_density(mkg_m3);
}

EMU_EXPORT(emu_sim_density) int32_t emu_sim_density(void)
{
    return sensor_sim_density();
}

EMU_EXPORT(emu_sim_set_temp) void emu_sim_set_temp(int32_t c100)
{
    if (c100 < -10000) {
        c100 = -10000;
    }
    if (c100 > 20000) {
        c100 = 20000;
    }
    sensor_sim_set_temp((int16_t)c100);
}

EMU_EXPORT(emu_sim_temp) int32_t emu_sim_temp(void)
{
    return sensor_sim_temp();
}

EMU_EXPORT(emu_sim_set_fault) void emu_sim_set_fault(uint32_t fault)
{
    if (fault <= (uint32_t)SENSOR_FAULT_CALIBRATING) {
        sensor_sim_set_fault((sensor_fault_t)fault);
    }
}

EMU_EXPORT(emu_sim_fault) uint32_t emu_sim_fault(void)
{
    return (uint32_t)sensor_sim_fault();
}

EMU_EXPORT(emu_sim_set_link_fault) void emu_sim_set_link_fault(uint32_t fault)
{
    if (fault <= (uint32_t)SENSOR_LINK_ERROR_REPLY) {
        sensor_sim_set_link_fault((sensor_link_fault_t)fault);
    }
}

EMU_EXPORT(emu_sim_link_fault) uint32_t emu_sim_link_fault(void)
{
    return (uint32_t)sensor_sim_link_fault();
}

EMU_EXPORT(emu_sim_set_data_error) void emu_sim_set_data_error(uint32_t on)
{
    sensor_sim_set_data_error(on != 0u);
}

EMU_EXPORT(emu_sim_data_error) uint32_t emu_sim_data_error(void)
{
    return sensor_sim_data_error() ? 1u : 0u;
}

EMU_EXPORT(emu_sim_set_battery_mv) void emu_sim_set_battery_mv(uint32_t mv)
{
    battery_sim_set_mv((uint16_t)mv);
}

EMU_EXPORT(emu_sim_battery_mv) uint32_t emu_sim_battery_mv(void)
{
    return battery_sim_mv();
}

EMU_EXPORT(emu_sim_measured_mkg) int32_t emu_sim_measured_mkg(void)
{
    return sensor_sim_measured_mkg();
}

EMU_EXPORT(emu_poll_now) void emu_poll_now(void)
{
    app_poll_now();
    app_render();
}

/* ---------- бузер ---------- */

EMU_EXPORT(emu_beep_seq) uint32_t emu_beep_seq(void)
{
    return buzzer_web_seq();
}

EMU_EXPORT(emu_beep_pattern) uint32_t emu_beep_pattern(void)
{
    return buzzer_web_pattern();
}
