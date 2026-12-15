#include <string.h>

#include "../../src/protocol/protocol.h"
#include "tt.h"

TT_TEST(protocol_crc16_ccitt_false_vector)
{
    const uint8_t data[] = "123456789";
    TT_ASSERT_EQ(proto_crc16(data, 9u), 0x29B1u);
    TT_ASSERT_EQ(proto_crc16(data, 0u), 0xFFFFu);
}

TT_TEST(protocol_encode_decode_roundtrip)
{
    const uint8_t payload[] = {1, 2, 3, 4, 5};
    uint8_t frame[PROTO_MAX_FRAME];
    uint8_t n = proto_encode(frame, 7u, PROTO_CMD_GET_MEAS, 0x42u, payload, 5u);
    TT_ASSERT_EQ(n, 13u);
    TT_ASSERT_EQ(frame[0], PROTO_SOF);
    TT_ASSERT_EQ(frame[1], PROTO_VER);
    proto_frame_t f;
    TT_ASSERT_EQ(proto_decode(frame, n, &f), PROTO_ERR_OK);
    TT_ASSERT_EQ(f.addr, 7u);
    TT_ASSERT_EQ(f.cmd, PROTO_CMD_GET_MEAS);
    TT_ASSERT_EQ(f.seq, 0x42u);
    TT_ASSERT_EQ(f.len, 5u);
    TT_ASSERT(memcmp(f.payload, payload, 5) == 0);
}

TT_TEST(protocol_rejects_broken_frames)
{
    uint8_t frame[PROTO_MAX_FRAME];
    uint8_t payload[3] = {9, 8, 7};
    uint8_t n = proto_encode(frame, 1u, PROTO_CMD_GET_CONFIG, 1u, payload, 3u);
    proto_frame_t f;
    TT_ASSERT_EQ(proto_decode(frame, (uint8_t)(n - 1u), &f), PROTO_ERR_LEN);
    frame[0] = 0u;
    TT_ASSERT_EQ(proto_decode(frame, n, &f), PROTO_ERR_SOF);
    frame[0] = PROTO_SOF;
    frame[1] = 2u;
    TT_ASSERT_EQ(proto_decode(frame, n, &f), PROTO_ERR_VER);
    frame[1] = PROTO_VER;
    frame[n - 1u] ^= 1u;
    TT_ASSERT_EQ(proto_decode(frame, n, &f), PROTO_ERR_CRC);
    TT_ASSERT_EQ(proto_decode(frame, 3u, &f), PROTO_ERR_SHORT);
}

TT_TEST(protocol_max_payload)
{
    uint8_t payload[PROTO_MAX_PAYLOAD];
    for (uint8_t i = 0; i < PROTO_MAX_PAYLOAD; i++) {
        payload[i] = i;
    }
    uint8_t frame[PROTO_MAX_FRAME];
    uint8_t n = proto_encode(frame, 1u, PROTO_CMD_GET_INFO, 1u, payload, PROTO_MAX_PAYLOAD);
    TT_ASSERT_EQ(n, PROTO_MAX_FRAME);
    proto_frame_t f;
    TT_ASSERT_EQ(proto_decode(frame, n, &f), PROTO_ERR_OK);
    TT_ASSERT_EQ(f.len, PROTO_MAX_PAYLOAD);
    TT_ASSERT_EQ(f.payload[63], 63u);
    TT_ASSERT_EQ(proto_encode(frame, 1u, 1u, 1u, payload, 65u), 0u);
}

TT_TEST(protocol_meas_payload)
{
    proto_meas_t m = {.density_mkg_m3 = 1234567,
                      .temp_c100 = -1234,
                      .status = 0x0005u,
                      .raw = 0xDEADBEEFu,
                      .quality = 87u,
                      .reserved = 0u,
                      .reserved2 = 0u};
    uint8_t buf[16];
    TT_ASSERT_EQ(proto_put_meas(buf, &m), 16u);
    proto_meas_t out;
    TT_ASSERT(proto_get_meas(buf, 16u, &out));
    TT_ASSERT_EQ(out.density_mkg_m3, 1234567);
    TT_ASSERT_EQ(out.temp_c100, -1234);
    TT_ASSERT_EQ(out.status, 0x0005u);
    TT_ASSERT_EQ(out.raw, 0xDEADBEEFu);
    TT_ASSERT_EQ(out.quality, 87u);
    TT_ASSERT(!proto_get_meas(buf, 15u, &out));
}

TT_TEST(protocol_config_payload)
{
    proto_config_t c;
    for (uint8_t i = 0; i < 8u; i++) {
        c.coeff[i] = (int32_t)(i * 1000);
    }
    c.zero_mkg_m3 = 2006;
    c.span_x1000 = 995;
    uint8_t buf[40];
    TT_ASSERT_EQ(proto_put_config(buf, &c), 40u);
    proto_config_t out;
    TT_ASSERT(proto_get_config(buf, 40u, &out));
    TT_ASSERT_EQ(out.coeff[7], 7000);
    TT_ASSERT_EQ(out.zero_mkg_m3, 2006);
    TT_ASSERT_EQ(out.span_x1000, 995);
    TT_ASSERT(!proto_get_config(buf, 39u, &out));
}

TT_TEST(protocol_info_and_diag_payloads)
{
    proto_info_t info;
    for (uint8_t i = 0; i < 12u; i++) {
        info.serial[i] = (char)('A' + i);
    }
    info.serial[12] = '\0';
    info.fw = 0x0102u;
    info.hw = 0x0200u;
    uint8_t buf[16];
    TT_ASSERT_EQ(proto_put_info(buf, &info), 16u);
    proto_info_t out;
    TT_ASSERT(proto_get_info(buf, 16u, &out));
    TT_ASSERT_EQ(out.fw, 0x0102u);
    TT_ASSERT_EQ(out.hw, 0x0200u);
    TT_ASSERT_STR(out.serial, "ABCDEFGHIJKL");

    proto_diag_t d = {.crc_err = 11u, .timeout = 22u, .temp_mcu_c100 = 3125, .flags = 3u};
    uint8_t dbuf[11];
    TT_ASSERT_EQ(proto_put_diag(dbuf, &d), 11u);
    proto_diag_t dout;
    TT_ASSERT(proto_get_diag(dbuf, 11u, &dout));
    TT_ASSERT_EQ(dout.crc_err, 11u);
    TT_ASSERT_EQ(dout.timeout, 22u);
    TT_ASSERT_EQ(dout.temp_mcu_c100, 3125);
    TT_ASSERT_EQ(dout.flags, 3u);
    TT_ASSERT(!proto_get_diag(dbuf, 10u, &dout));
}

TT_TEST(protocol_arbitrary_input_is_bounded)
{
    /* Любые байты любой длины не должны выводить разбор за границы: ASan ловит OOB. */
    uint8_t buf[256];
    for (uint16_t len = 0; len < 256u; len++) {
        uint32_t x = 0x9E3779B9u ^ (uint32_t)len;
        for (uint16_t i = 0; i < len; i++) {
            x = x * 1664525u + 1013904223u;
            buf[i] = (uint8_t)(x >> 24);
        }
        proto_frame_t f;
        (void)proto_decode(buf, (uint8_t)len, &f);
        /* payload-функции должны переживать произвольный буфер без падения. */
        proto_meas_t m;
        (void)proto_get_meas(buf, (uint8_t)len, &m);
    }

    /* Без NUL в serial строка всё равно завершается. */
    uint8_t info_buf[16];
    for (uint8_t i = 0; i < 16u; i++) {
        info_buf[i] = 'X';
    }
    proto_info_t info;
    TT_ASSERT(proto_get_info(info_buf, 16u, &info));
    TT_ASSERT_STR(info.serial, "XXXXXXXXXXXX");

    /* payload больше максимума не кодируется. */
    uint8_t frame[PROTO_MAX_FRAME];
    TT_ASSERT_EQ(proto_encode(frame, 1u, 1u, 1u, NULL, 65u), 0u);
}

TT_TEST(protocol_error_payload)
{
    const uint8_t payload[] = {0x01u, 0x06u, 0u, 0u};
    uint8_t orig = 0u;
    uint8_t code = 0u;
    TT_ASSERT(proto_get_error(payload, 4u, &orig, &code));
    TT_ASSERT_EQ(orig, 0x01u);
    TT_ASSERT_EQ(code, 0x06u);
    TT_ASSERT(!proto_get_error(payload, 1u, &orig, &code));
}
