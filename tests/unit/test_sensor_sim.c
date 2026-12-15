#include <string.h>

#include "../../src/measure/sensor_sim.h"
#include "tt.h"

/* Отправить запрос модели и разобрать ответ; false — нет валидного кадра. */
static bool sim_request(uint8_t addr, uint8_t cmd, const uint8_t *payload, uint8_t len,
                        proto_frame_t *out)
{
    uint8_t req[PROTO_MAX_FRAME];
    uint8_t resp[PROTO_MAX_FRAME];
    uint8_t rl = 0u;
    uint8_t n = proto_encode(req, addr, cmd, 7u, payload, len);
    if (n == 0u || !sensor_sim_exchange(req, n, resp, (uint8_t)sizeof resp, &rl)) {
        return false;
    }
    return proto_decode(resp, rl, out) == PROTO_ERR_OK;
}

static bool get_meas(proto_meas_t *m)
{
    proto_frame_t f;
    if (!sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f) || f.len != 16u) {
        return false;
    }
    return proto_get_meas(f.payload, f.len, m);
}

static void put_i32(uint8_t *p, int32_t v)
{
    uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)(u & 0xFFu);
    p[1] = (uint8_t)((u >> 8) & 0xFFu);
    p[2] = (uint8_t)((u >> 16) & 0xFFu);
    p[3] = (uint8_t)(u >> 24);
}

static bool cal_point(uint8_t medium, int32_t ref)
{
    uint8_t payload[5];
    payload[0] = medium;
    put_i32(payload + 1, ref);
    proto_frame_t f;
    if (!sim_request(1u, PROTO_CMD_CAL_START, payload, 5u, &f) || f.cmd != 0x85u) {
        return false;
    }
    if (!sim_request(1u, PROTO_CMD_CAL_STOP, NULL, 0u, &f) || f.cmd != 0x86u || f.len != 4u) {
        return false;
    }
    return true;
}

TT_TEST(sensor_default_measurement_has_path_error)
{
    sensor_sim_reset();
    TT_ASSERT(sensor_sim_data_error());
    TT_ASSERT_EQ(sensor_sim_measured_mkg(), 1007000);
    sensor_sim_set_data_error(false);
    TT_ASSERT_EQ(sensor_sim_measured_mkg(), 1000000);
    proto_meas_t m;
    TT_ASSERT(get_meas(&m));
    TT_ASSERT_EQ(m.density_mkg_m3, 1000000);
    TT_ASSERT_EQ(m.temp_c100, 2500);
    TT_ASSERT_EQ(m.status, PROTO_ST_VALID);
    TT_ASSERT_EQ(m.quality, 99u);
}

TT_TEST(sensor_fault_status_bits)
{
    sensor_sim_reset();
    sensor_sim_set_fault(SENSOR_FAULT_NO_CAL);
    proto_meas_t m;
    TT_ASSERT(get_meas(&m));
    TT_ASSERT((m.status & PROTO_ST_VALID) != 0u);
    TT_ASSERT((m.status & PROTO_ST_NO_CAL) != 0u);
    sensor_sim_set_fault(SENSOR_FAULT_OUT_RANGE);
    TT_ASSERT(get_meas(&m));
    TT_ASSERT((m.status & PROTO_ST_OUT_RANGE) != 0u);
    TT_ASSERT((m.status & PROTO_ST_VALID) == 0u);
    sensor_sim_set_fault(SENSOR_FAULT_SENSOR_ERR);
    TT_ASSERT(get_meas(&m));
    TT_ASSERT((m.status & PROTO_ST_SENSOR_ERR) != 0u);
    TT_ASSERT((m.status & PROTO_ST_VALID) == 0u);
    sensor_sim_set_fault(SENSOR_FAULT_OVERHEAT);
    TT_ASSERT(get_meas(&m));
    TT_ASSERT((m.status & PROTO_ST_OVERHEAT) != 0u);
    TT_ASSERT((m.status & PROTO_ST_VALID) != 0u);
    sensor_sim_set_fault(SENSOR_FAULT_CALIBRATING);
    TT_ASSERT(get_meas(&m));
    TT_ASSERT((m.status & PROTO_ST_CALIBRATE) != 0u);
}

TT_TEST(sensor_link_faults)
{
    sensor_sim_reset();
    proto_frame_t f;
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    sensor_sim_set_link_fault(SENSOR_LINK_TIMEOUT);
    TT_ASSERT(!sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    sensor_sim_set_link_fault(SENSOR_LINK_BAD_CRC);
    TT_ASSERT(!sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    sensor_sim_set_link_fault(SENSOR_LINK_BAD_ADDR);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    TT_ASSERT_EQ(f.addr, 0u);
    sensor_sim_set_link_fault(SENSOR_LINK_BAD_SEQ);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    TT_ASSERT_EQ(f.seq, 6u);
    sensor_sim_set_link_fault(SENSOR_LINK_ERROR_REPLY);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_ERROR);
    uint8_t orig = 0u;
    uint8_t code = 0u;
    TT_ASSERT(proto_get_error(f.payload, f.len, &orig, &code));
    TT_ASSERT_EQ(orig, PROTO_CMD_GET_MEAS);
    TT_ASSERT_EQ(code, PROTO_ERRC_SENSOR);
}

TT_TEST(sensor_config_set_get)
{
    sensor_sim_reset();
    proto_frame_t f;
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_CONFIG, NULL, 0u, &f));
    proto_config_t c;
    TT_ASSERT(proto_get_config(f.payload, f.len, &c));
    TT_ASSERT_EQ(c.zero_mkg_m3, 0);
    TT_ASSERT_EQ(c.span_x1000, 1000);
    c.zero_mkg_m3 = 2000;
    c.span_x1000 = 995;
    uint8_t payload[40];
    proto_put_config(payload, &c);
    TT_ASSERT(sim_request(1u, PROTO_CMD_SET_CONFIG, payload, 40u, &f));
    TT_ASSERT_EQ(f.cmd, 0x84u);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_CONFIG, NULL, 0u, &f));
    TT_ASSERT(proto_get_config(f.payload, f.len, &c));
    TT_ASSERT_EQ(c.zero_mkg_m3, 2000);
    TT_ASSERT_EQ(c.span_x1000, 995);
    c.span_x1000 = 0;
    proto_put_config(payload, &c);
    TT_ASSERT(sim_request(1u, PROTO_CMD_SET_CONFIG, payload, 40u, &f));
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_ERROR);
    uint8_t code = 0u;
    TT_ASSERT(proto_get_error(f.payload, f.len, NULL, &code));
    TT_ASSERT_EQ(code, PROTO_ERRC_BAD_PARAM);
}

TT_TEST(sensor_calibration_air_and_water)
{
    sensor_sim_reset();
    sensor_sim_set_density(1200); /* 1.200 кг/м³ — воздух */
    proto_frame_t f;
    TT_ASSERT(cal_point(0u, 1200));

    sensor_sim_set_density(998200); /* 998.200 кг/м³ — вода */
    TT_ASSERT(cal_point(1u, 998200));

    sensor_sim_set_density(1000000); /* 1000.000 кг/м³ — проверка */
    int32_t err = sensor_sim_measured_mkg() - 1000000;
    TT_ASSERT(err >= -100 && err <= 100);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_CONFIG, NULL, 0u, &f));
    proto_config_t c;
    TT_ASSERT(proto_get_config(f.payload, f.len, &c));
    TT_ASSERT_EQ(c.span_x1000, 995);
    TT_ASSERT_EQ(c.zero_mkg_m3, 2000);
}

TT_TEST(sensor_calibration_errors_and_zero)
{
    sensor_sim_reset();
    proto_frame_t f;
    TT_ASSERT(sim_request(1u, PROTO_CMD_CAL_STOP, NULL, 0u, &f));
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_ERROR);
    uint8_t code = 0u;
    TT_ASSERT(proto_get_error(f.payload, f.len, NULL, &code));
    TT_ASSERT_EQ(code, PROTO_ERRC_NO_CAL);

    sensor_sim_set_density(1000000);
    sensor_sim_set_link_fault(SENSOR_LINK_OK);
    TT_ASSERT(sim_request(1u, PROTO_CMD_ZERO, NULL, 0u, &f));
    TT_ASSERT_EQ(sensor_sim_measured_mkg(), 0);
    uint8_t payload[5] = {2u, 0u, 0u, 0u, 0u};
    TT_ASSERT(sim_request(1u, PROTO_CMD_CAL_START, payload, 5u, &f));
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_ERROR);
}

TT_TEST(sensor_address_and_baud_commands)
{
    sensor_sim_reset();
    proto_frame_t f;
    uint8_t addr = 5u;
    TT_ASSERT(sim_request(1u, PROTO_CMD_SET_ADDR, &addr, 1u, &f));
    TT_ASSERT_EQ(f.cmd, 0x8Cu);
    TT_ASSERT_EQ(f.addr, 1u); /* ответ уходит на адрес запроса */
    TT_ASSERT_EQ(sensor_sim_address(), 5u);
    TT_ASSERT(!sim_request(1u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    TT_ASSERT(sim_request(5u, PROTO_CMD_GET_MEAS, NULL, 0u, &f));
    uint8_t baud = 3u;
    TT_ASSERT(sim_request(5u, PROTO_CMD_SET_BAUD, &baud, 1u, &f));
    TT_ASSERT_EQ(sensor_sim_baud(), 3u);
    addr = 0u;
    TT_ASSERT(sim_request(5u, PROTO_CMD_SET_ADDR, &addr, 1u, &f));
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_ERROR);
}

TT_TEST(sensor_info_and_diag)
{
    sensor_sim_reset();
    proto_frame_t f;
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_INFO, NULL, 0u, &f));
    proto_info_t info;
    TT_ASSERT(proto_get_info(f.payload, f.len, &info));
    TT_ASSERT_STR(info.serial, "PRZ000000001");
    TT_ASSERT_EQ(info.fw, 0x0100u);
    TT_ASSERT_EQ(info.hw, 0x0200u);
    TT_ASSERT(sim_request(1u, PROTO_CMD_GET_DIAG, NULL, 0u, &f));
    proto_diag_t d;
    TT_ASSERT(proto_get_diag(f.payload, f.len, &d));
    TT_ASSERT_EQ(d.temp_mcu_c100, 3000);
}
