/* API эмулятора, экспортируемое из WebAssembly в web/emulator.js. */
#ifndef EMU_API_H
#define EMU_API_H

#include <stdint.h>

void emu_init(void);
void emu_button(uint32_t btn, uint32_t down); /* btn_id_t, 1 — нажата */
void emu_key(int32_t key);                    /* логическое событие ui_key_t */
void emu_tick(uint32_t elapsed_ms);
void emu_render(void);

/* дисплей */
const uint8_t *emu_display_ram(void);
uint32_t emu_contrast(void);
uint32_t emu_inverted(void);
uint32_t emu_powered(void);
uint32_t emu_flush_count(void);

/* состояние прибора */
uint32_t emu_is_on(void);
uint32_t emu_screen_on(void);
uint32_t emu_screen_id(void);
uint32_t emu_menu_depth(void);
uint32_t emu_selected(void);
uint32_t emu_editing(void);
const char *emu_title(void);
int32_t emu_brightness(void);
uint32_t emu_lang(void);

/* измерение и связь */
int32_t emu_density_mkg_m3(void);
const char *emu_density_text(void);      /* плотность в выбранных единицах (как на главном) */
uint32_t emu_density_unit(void);         /* FMT_DENSITY_* */
const char *emu_density_unit_text(void); /* «кг/м³» или «г/см³» */
const char *emu_format_density(int32_t mkg_m3, uint32_t frac_kg);
int32_t emu_temp_c100(void);
uint32_t emu_status(void);
uint32_t emu_raw(void);
uint32_t emu_quality(void);
uint32_t emu_link_ok(void);
uint32_t emu_meas_valid(void);
uint32_t emu_have_meas(void);
uint32_t emu_fail_cycles(void);
uint32_t emu_error_code(void);
uint32_t emu_ok_count(void);
uint32_t emu_crc_err_count(void);
uint32_t emu_timeout_count(void);
uint32_t emu_frame_err_count(void);
uint32_t emu_error_count(void);
uint32_t emu_battery_mv(void);
uint32_t emu_battery_percent(void);
uint32_t emu_alarm_active(void);
uint32_t emu_recording(void);
uint32_t emu_sensor_addr(void);
uint32_t emu_sensor_addr_new(void);
uint32_t emu_sensor_baud(void);
uint32_t emu_sensor_baud_new(void);
uint32_t emu_poll_ms(void);
uint32_t emu_log_ms(void);
uint32_t emu_screen_timeout_ms(void);
int32_t emu_alarm_low(void);
int32_t emu_alarm_high(void);
uint32_t emu_alarm_enabled(void);
uint32_t emu_cal_medium(void);
int32_t emu_cal_ref_d10(void);
int32_t emu_cal_zero_mkg_m3(void);
int32_t emu_cal_span_x1000(void);
uint32_t emu_cal_cfg_valid(void);
const char *emu_sensor_serial(void);
uint32_t emu_sensor_fw(void);
uint32_t emu_sensor_hw(void);
uint32_t emu_info_valid(void);
uint32_t emu_clock_epoch(void);
void emu_clock_set(uint32_t epoch);
const char *emu_warning_text(void);
const char *emu_status_text(void);
uint32_t emu_baud_rate(void);

/* журнал */
uint32_t emu_journal_count(void);
uint32_t emu_journal_capacity(void);
const uint8_t *emu_journal_entry(uint32_t idx);
void emu_journal_clear(void);

/* имитация датчика, батареи и канала */
void emu_sim_set_density(int32_t mkg_m3);
int32_t emu_sim_density(void);
void emu_sim_set_temp(int32_t c100);
int32_t emu_sim_temp(void);
void emu_sim_set_fault(uint32_t fault);
uint32_t emu_sim_fault(void);
void emu_sim_set_link_fault(uint32_t fault);
uint32_t emu_sim_link_fault(void);
void emu_sim_set_data_error(uint32_t on);
uint32_t emu_sim_data_error(void);
void emu_sim_set_battery_mv(uint32_t mv);
uint32_t emu_sim_battery_mv(void);
int32_t emu_sim_measured_mkg(void);
void emu_poll_now(void);

/* бузер */
uint32_t emu_beep_seq(void);
uint32_t emu_beep_pattern(void);

#endif /* EMU_API_H */
