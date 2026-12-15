#include "protocol.h"

uint16_t proto_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (uint8_t bit = 0; bit < 8u; bit++) {
            crc = (crc & 0x8000u) != 0u ? (uint16_t)((uint16_t)(crc << 1) ^ 0x1021u)
                                        : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint8_t proto_encode(uint8_t *out, uint8_t addr, uint8_t cmd, uint8_t seq, const uint8_t *payload,
                     uint8_t payload_len)
{
    if (payload_len > PROTO_MAX_PAYLOAD) {
        return 0u;
    }
    out[0] = PROTO_SOF;
    out[1] = PROTO_VER;
    out[2] = addr;
    out[3] = cmd;
    out[4] = seq;
    out[5] = payload_len;
    for (uint8_t i = 0; i < payload_len; i++) {
        out[PROTO_HEADER_LEN + i] = payload != NULL ? payload[i] : 0u;
    }
    uint16_t crc = proto_crc16(out + 1, (size_t)(5u + payload_len));
    out[PROTO_HEADER_LEN + payload_len] = (uint8_t)(crc & 0xFFu);
    out[PROTO_HEADER_LEN + payload_len + 1u] = (uint8_t)(crc >> 8);
    return (uint8_t)(PROTO_OVERHEAD + payload_len);
}

proto_err_t proto_decode(const uint8_t *buf, uint8_t len, proto_frame_t *out)
{
    if (len < PROTO_OVERHEAD) {
        return PROTO_ERR_SHORT;
    }
    if (buf[0] != PROTO_SOF) {
        return PROTO_ERR_SOF;
    }
    if (buf[1] != PROTO_VER) {
        return PROTO_ERR_VER;
    }
    uint8_t payload_len = buf[5];
    if (payload_len > PROTO_MAX_PAYLOAD || (uint8_t)(PROTO_OVERHEAD + payload_len) != len) {
        return PROTO_ERR_LEN;
    }
    uint16_t want = get_u16(buf + PROTO_HEADER_LEN + payload_len);
    uint16_t got = proto_crc16(buf + 1, (size_t)(5u + payload_len));
    if (want != got) {
        return PROTO_ERR_CRC;
    }
    if (out != NULL) {
        out->addr = buf[2];
        out->cmd = buf[3];
        out->seq = buf[4];
        out->len = payload_len;
        for (uint8_t i = 0; i < payload_len; i++) {
            out->payload[i] = buf[PROTO_HEADER_LEN + i];
        }
    }
    return PROTO_ERR_OK;
}

uint8_t proto_put_meas(uint8_t *out, const proto_meas_t *m)
{
    put_u32(out, (uint32_t)m->density_mkg_m3);
    put_u16(out + 4, (uint16_t)m->temp_c100);
    put_u16(out + 6, m->status);
    put_u32(out + 8, m->raw);
    out[12] = m->quality;
    out[13] = m->reserved;
    put_u16(out + 14, m->reserved2);
    return 16u;
}

bool proto_get_meas(const uint8_t *in, uint8_t len, proto_meas_t *m)
{
    if (len != 16u) {
        return false;
    }
    m->density_mkg_m3 = (int32_t)get_u32(in);
    m->temp_c100 = (int16_t)get_u16(in + 4);
    m->status = get_u16(in + 6);
    m->raw = get_u32(in + 8);
    m->quality = in[12];
    m->reserved = in[13];
    m->reserved2 = get_u16(in + 14);
    return true;
}

uint8_t proto_put_config(uint8_t *out, const proto_config_t *c)
{
    for (uint8_t i = 0; i < 8u; i++) {
        put_u32(out + i * 4u, (uint32_t)c->coeff[i]);
    }
    put_u32(out + 32, (uint32_t)c->zero_mkg_m3);
    put_u32(out + 36, (uint32_t)c->span_x1000);
    return 40u;
}

bool proto_get_config(const uint8_t *in, uint8_t len, proto_config_t *c)
{
    if (len != 40u) {
        return false;
    }
    for (uint8_t i = 0; i < 8u; i++) {
        c->coeff[i] = (int32_t)get_u32(in + i * 4u);
    }
    c->zero_mkg_m3 = (int32_t)get_u32(in + 32);
    c->span_x1000 = (int32_t)get_u32(in + 36);
    return true;
}

uint8_t proto_put_info(uint8_t *out, const proto_info_t *i)
{
    for (uint8_t n = 0; n < 12u; n++) {
        out[n] = i->serial[n] != '\0' ? (uint8_t)i->serial[n] : 0u;
    }
    put_u16(out + 12, i->fw);
    put_u16(out + 14, i->hw);
    return 16u;
}

bool proto_get_info(const uint8_t *in, uint8_t len, proto_info_t *i)
{
    if (len != 16u) {
        return false;
    }
    for (uint8_t n = 0; n < 12u; n++) {
        i->serial[n] = in[n] != 0u ? (char)in[n] : '\0';
        if (in[n] == 0u) {
            for (uint8_t k = (uint8_t)(n + 1u); k <= 12u; k++) {
                i->serial[k] = '\0';
            }
            break;
        }
    }
    i->serial[12] = '\0';
    i->fw = get_u16(in + 12);
    i->hw = get_u16(in + 14);
    return true;
}

uint8_t proto_put_diag(uint8_t *out, const proto_diag_t *d)
{
    put_u32(out, d->crc_err);
    put_u32(out + 4, d->timeout);
    put_u16(out + 8, d->temp_mcu_c100);
    out[10] = d->flags;
    return 11u;
}

bool proto_get_diag(const uint8_t *in, uint8_t len, proto_diag_t *d)
{
    if (len != 11u) {
        return false;
    }
    d->crc_err = get_u32(in);
    d->timeout = get_u32(in + 4);
    d->temp_mcu_c100 = get_u16(in + 8);
    d->flags = in[10];
    return true;
}

bool proto_get_error(const uint8_t *in, uint8_t len, uint8_t *orig_cmd, uint8_t *err_code)
{
    if (len < 2u) {
        return false;
    }
    if (orig_cmd != NULL) {
        *orig_cmd = in[0];
    }
    if (err_code != NULL) {
        *err_code = in[1];
    }
    return true;
}
