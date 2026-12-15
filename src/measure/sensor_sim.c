#include "sensor_sim.h"

#define SENSOR_DENSITY_MAX_MKG 3000000 /* 3000.000 кг/м³ */
#define SENSOR_TEMP_MIN_C100   (-10000)
#define SENSOR_TEMP_MAX_C100   20000
#define SENSOR_RAW_GAIN_X1000  1005
#define SENSOR_RAW_OFFSET_MKG  2000
#define SENSOR_SPAN_MIN        500
#define SENSOR_SPAN_MAX        2000

static int32_t true_density = 1000000; /* 1000.000 кг/м³ */
static int16_t true_temp = 2500;
static sensor_fault_t fault = SENSOR_FAULT_NONE;
static sensor_link_fault_t link_fault = SENSOR_LINK_OK;
static bool data_error = true;
static uint8_t address = SENSOR_ADDR_DEFAULT;
static uint8_t baud = SENSOR_BAUD_DEFAULT;

static proto_config_t cfg;
static bool cal_active;
static uint8_t cal_medium;
static int32_t cal_ref;
static bool have_air;
static bool have_water;
static int32_t air_raw, air_ref;
static int32_t water_raw, water_ref;
static uint32_t diag_crc_err;
static uint32_t diag_timeout;

static void config_factory(void)
{
    for (uint8_t i = 0; i < 8u; i++) {
        cfg.coeff[i] = 0;
    }
    cfg.zero_mkg_m3 = 0;
    cfg.span_x1000 = 1000;
}

void sensor_sim_reset(void)
{
    true_density = 1000000;
    true_temp = 2500;
    fault = SENSOR_FAULT_NONE;
    link_fault = SENSOR_LINK_OK;
    data_error = true;
    address = SENSOR_ADDR_DEFAULT;
    baud = SENSOR_BAUD_DEFAULT;
    config_factory();
    cal_active = false;
    cal_medium = 0u;
    cal_ref = 0;
    have_air = false;
    have_water = false;
    air_raw = air_ref = 0;
    water_raw = water_ref = 0;
    diag_crc_err = 0u;
    diag_timeout = 0u;
}

void sensor_sim_set_density(int32_t mkg_m3)
{
    if (mkg_m3 < 0) {
        mkg_m3 = 0;
    }
    if (mkg_m3 > SENSOR_DENSITY_MAX_MKG) {
        mkg_m3 = SENSOR_DENSITY_MAX_MKG;
    }
    true_density = mkg_m3;
}

int32_t sensor_sim_density(void)
{
    return true_density;
}

void sensor_sim_set_temp(int16_t c100)
{
    if (c100 < SENSOR_TEMP_MIN_C100) {
        c100 = SENSOR_TEMP_MIN_C100;
    }
    if (c100 > SENSOR_TEMP_MAX_C100) {
        c100 = SENSOR_TEMP_MAX_C100;
    }
    true_temp = c100;
}

int16_t sensor_sim_temp(void)
{
    return true_temp;
}

void sensor_sim_set_fault(sensor_fault_t f)
{
    if (f < SENSOR_FAULT_COUNT) {
        fault = f;
    }
}

sensor_fault_t sensor_sim_fault(void)
{
    return fault;
}

void sensor_sim_set_link_fault(sensor_link_fault_t f)
{
    if (f <= SENSOR_LINK_ERROR_REPLY) {
        link_fault = f;
    }
}

sensor_link_fault_t sensor_sim_link_fault(void)
{
    return link_fault;
}

void sensor_sim_set_data_error(bool on)
{
    data_error = on;
}

bool sensor_sim_data_error(void)
{
    return data_error;
}

void sensor_sim_set_address(uint8_t addr)
{
    if (addr >= 1u && addr <= 247u) {
        address = addr;
    }
}

uint8_t sensor_sim_address(void)
{
    return address;
}

void sensor_sim_set_baud(uint8_t baud_code)
{
    if (baud_code <= 4u) {
        baud = baud_code;
    }
}

uint8_t sensor_sim_baud(void)
{
    return baud;
}

static int32_t raw_measurement(void)
{
    int64_t raw = true_density;
    if (data_error) {
        raw = raw * SENSOR_RAW_GAIN_X1000 / 1000;
        raw += SENSOR_RAW_OFFSET_MKG;
    }
    return (int32_t)raw;
}

int32_t sensor_sim_measured_mkg(void)
{
    int64_t measured = (int64_t)(raw_measurement() - cfg.zero_mkg_m3) * cfg.span_x1000 / 1000;
    return (int32_t)measured;
}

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

static int32_t clamp_span(int64_t span)
{
    if (span < SENSOR_SPAN_MIN) {
        span = SENSOR_SPAN_MIN;
    }
    if (span > SENSOR_SPAN_MAX) {
        span = SENSOR_SPAN_MAX;
    }
    return (int32_t)span;
}

static void recompute_calibration(void)
{
    if (have_air && have_water) {
        int64_t den = (int64_t)water_raw - air_raw;
        int64_t num = (int64_t)(water_ref - air_ref) * 1000;
        if (den != 0 && num != 0) {
            int32_t span = clamp_span(num / den);
            int64_t zero = (int64_t)air_raw - (int64_t)air_ref * 1000 / span;
            cfg.span_x1000 = span;
            cfg.zero_mkg_m3 = (int32_t)zero;
        }
    } else if (have_air) {
        if (cfg.span_x1000 != 0) {
            int64_t zero = (int64_t)air_raw - (int64_t)air_ref * 1000 / cfg.span_x1000;
            cfg.zero_mkg_m3 = (int32_t)zero;
        }
    } else if (have_water) {
        int64_t den = (int64_t)water_raw - cfg.zero_mkg_m3;
        if (den != 0) {
            cfg.span_x1000 = clamp_span((int64_t)water_ref * 1000 / den);
        }
    }
}

static uint8_t quality_for_fault(void)
{
    switch (fault) {
    case SENSOR_FAULT_OVERHEAT:
    case SENSOR_FAULT_UNDERCOOL:
        return 80u;
    case SENSOR_FAULT_NO_CAL:
        return 70u;
    case SENSOR_FAULT_OUT_RANGE:
    case SENSOR_FAULT_SENSOR_ERR:
        return 0u;
    case SENSOR_FAULT_LOW_SUPPLY:
        return 50u;
    case SENSOR_FAULT_CALIBRATING:
        return 90u;
    case SENSOR_FAULT_NONE:
    case SENSOR_FAULT_COUNT:
        break;
    }
    return 99u;
}

static uint16_t status_bits(void)
{
    uint16_t st = PROTO_ST_VALID;
    switch (fault) {
    case SENSOR_FAULT_OVERHEAT:
        st |= PROTO_ST_OVERHEAT;
        break;
    case SENSOR_FAULT_UNDERCOOL:
        st |= PROTO_ST_UNDERCOOL;
        break;
    case SENSOR_FAULT_NO_CAL:
        st |= PROTO_ST_NO_CAL;
        break;
    case SENSOR_FAULT_OUT_RANGE:
        st |= PROTO_ST_OUT_RANGE;
        st &= (uint16_t)~PROTO_ST_VALID;
        break;
    case SENSOR_FAULT_SENSOR_ERR:
        st |= PROTO_ST_SENSOR_ERR;
        st &= (uint16_t)~PROTO_ST_VALID;
        break;
    case SENSOR_FAULT_LOW_SUPPLY:
        st |= PROTO_ST_LOW_SUPPLY;
        break;
    case SENSOR_FAULT_CALIBRATING:
        st |= PROTO_ST_CALIBRATE;
        break;
    case SENSOR_FAULT_NONE:
    case SENSOR_FAULT_COUNT:
        break;
    }
    if (cal_active) {
        st |= PROTO_ST_CALIBRATE;
    }
    return st;
}

static uint8_t handle_command(const proto_frame_t *f, uint8_t *payload, uint8_t *perr)
{
    *perr = 0u;
    switch (f->cmd) {
    case PROTO_CMD_GET_MEAS: {
        proto_meas_t m;
        m.density_mkg_m3 = sensor_sim_measured_mkg();
        m.temp_c100 = true_temp;
        m.status = status_bits();
        m.raw = (uint32_t)(raw_measurement() / 10);
        m.quality = quality_for_fault();
        m.reserved = 0u;
        m.reserved2 = 0u;
        return proto_put_meas(payload, &m);
    }
    case PROTO_CMD_GET_INFO: {
        proto_info_t info;
        for (uint8_t i = 0; i < 12u; i++) {
            info.serial[i] = '\0';
        }
        const char *sn = "PRZ000000001";
        for (uint8_t i = 0; i < 12u; i++) {
            info.serial[i] = sn[i];
        }
        info.serial[12] = '\0';
        info.fw = 0x0100u;
        info.hw = 0x0200u;
        return proto_put_info(payload, &info);
    }
    case PROTO_CMD_GET_CONFIG:
        return proto_put_config(payload, &cfg);
    case PROTO_CMD_SET_CONFIG: {
        proto_config_t c;
        if (!proto_get_config(f->payload, f->len, &c) || c.span_x1000 == 0) {
            *perr = PROTO_ERRC_BAD_PARAM;
            return 0u;
        }
        cfg = c;
        have_air = false;
        have_water = false;
        return 0u;
    }
    case PROTO_CMD_CAL_START:
        if (f->len != 5u) {
            *perr = PROTO_ERRC_BAD_PARAM;
            return 0u;
        }
        cal_medium = f->payload[0];
        cal_ref = get_i32(f->payload + 1);
        if (cal_medium > 1u || cal_ref < 0) {
            *perr = PROTO_ERRC_BAD_PARAM;
            return 0u;
        }
        cal_active = true;
        return 0u;
    case PROTO_CMD_CAL_STOP: {
        if (!cal_active) {
            *perr = PROTO_ERRC_NO_CAL;
            return 0u;
        }
        int32_t raw = raw_measurement();
        if (cal_medium == 0u) {
            have_air = true;
            air_raw = raw;
            air_ref = cal_ref;
        } else {
            have_water = true;
            water_raw = raw;
            water_ref = cal_ref;
        }
        recompute_calibration();
        cal_active = false;
        put_i32(payload, cfg.zero_mkg_m3);
        return 4u;
    }
    case PROTO_CMD_ZERO: {
        cfg.zero_mkg_m3 = raw_measurement();
        cfg.span_x1000 = 1000;
        have_air = false;
        have_water = false;
        return 0u;
    }
    case PROTO_CMD_RESET:
        config_factory();
        have_air = false;
        have_water = false;
        cal_active = false;
        diag_crc_err = 0u;
        diag_timeout = 0u;
        return 0u;
    case PROTO_CMD_GET_DIAG: {
        proto_diag_t d;
        d.crc_err = diag_crc_err;
        d.timeout = diag_timeout;
        d.temp_mcu_c100 = (uint16_t)(int16_t)(true_temp + 500);
        d.flags = 0u;
        return proto_put_diag(payload, &d);
    }
    case PROTO_CMD_SET_ADDR:
        if (f->len != 1u || f->payload[0] < 1u || f->payload[0] > 247u) {
            *perr = PROTO_ERRC_BAD_PARAM;
            return 0u;
        }
        address = f->payload[0];
        return 0u;
    case PROTO_CMD_SET_BAUD:
        if (f->len != 1u || f->payload[0] > 4u) {
            *perr = PROTO_ERRC_BAD_PARAM;
            return 0u;
        }
        baud = f->payload[0];
        return 0u;
    default:
        *perr = PROTO_ERRC_UNKNOWN_CMD;
        return 0u;
    }
}

bool sensor_sim_exchange(const uint8_t *req, uint8_t req_len, uint8_t *resp, uint8_t resp_cap,
                         uint8_t *resp_len)
{
    *resp_len = 0u;
    proto_frame_t f;
    proto_err_t err = proto_decode(req, req_len, &f);
    if (err != PROTO_ERR_OK) {
        if (err == PROTO_ERR_CRC) {
            diag_crc_err++;
        }
        return false;
    }
    if (f.addr != address || (f.cmd & 0x80u) != 0u) {
        return false;
    }
    if (link_fault == SENSOR_LINK_TIMEOUT) {
        return false;
    }
    uint8_t req_addr = f.addr; /* ответ уходит на адрес запроса, даже если SET_ADDR его меняет */
    if (link_fault == SENSOR_LINK_ERROR_REPLY) {
        uint8_t payload[4] = {f.cmd, PROTO_ERRC_SENSOR, 0u, 0u};
        uint8_t n = proto_encode(resp, req_addr, PROTO_CMD_ERROR, f.seq, payload, 4u);
        if (n > resp_cap) {
            return false;
        }
        *resp_len = n;
        return true;
    }

    uint8_t payload[PROTO_MAX_PAYLOAD];
    uint8_t perr = 0u;
    uint8_t plen = handle_command(&f, payload, &perr);
    uint8_t cmd = (uint8_t)(f.cmd | 0x80u);
    if (perr != 0u) {
        payload[0] = f.cmd;
        payload[1] = perr;
        payload[2] = 0u;
        payload[3] = 0u;
        plen = 4u;
        cmd = PROTO_CMD_ERROR;
    }
    uint8_t r_addr = req_addr;
    uint8_t r_seq = f.seq;
    if (link_fault == SENSOR_LINK_BAD_ADDR) {
        r_addr ^= 0x01u;
    } else if (link_fault == SENSOR_LINK_BAD_SEQ) {
        r_seq ^= 0x01u;
    }
    uint8_t n = proto_encode(resp, r_addr, cmd, r_seq, payload, plen);
    if (n > resp_cap) {
        return false;
    }
    if (link_fault == SENSOR_LINK_BAD_CRC && n >= 2u) {
        resp[n - 1u] ^= 0x01u;
    }
    *resp_len = n;
    return true;
}
