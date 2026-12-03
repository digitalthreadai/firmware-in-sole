#include "sense.h"
#include <string.h>

#define IMU_FIFO_CTRL1 0x07u
#define IMU_FIFO_CTRL3 0x09u
#define IMU_FIFO_CTRL4 0x0Au
#define IMU_CTRL1 0x10u
#define IMU_CTRL2 0x11u
#define IMU_CTRL3 0x12u
#define IMU_CTRL6 0x15u
#define IMU_CTRL8 0x17u

sample_plan_t sense_plan(power_mode_t m)
{
    sample_plan_t p = {0u, 0u, 0, 0u};
    switch (m) {
    case MODE_SESSION:
        p.pressure_hz = 200u; p.imu_odr_hz = 480u; p.gyro_on = 1; p.imu_fifo_watermark_sets = 12u;
        break;
    case MODE_WEAR:
    case MODE_SYNC:
        p.pressure_hz = 25u; p.imu_odr_hz = 30u; p.gyro_on = 0; p.imu_fifo_watermark_sets = 8u;
        break;
    default:
        break;
    }
    return p;
}

/* ODR codes of the LSM6DSV family, in Hz x 8 (1.875 Hz .. 7.68 kHz) */
static const uint32_t ODR_HZ_X8[13] = {0u, 15u, 60u, 120u, 240u, 480u, 960u, 1920u, 3840u, 7680u, 15360u, 30720u, 61440u};

uint32_t imu_odr_hz_from_code(uint8_t code)
{
    return code < 13u ? ODR_HZ_X8[code] / 8u : 0u;
}

static uint8_t odr_code(uint32_t hz)
{
    for (uint8_t c = 1u; c < 13u; c++) {
        if (imu_odr_hz_from_code(c) >= hz) return c;
    }
    return 12u;
}

size_t imu_config(power_mode_t m, reg_write_t *out, size_t cap)
{
    sample_plan_t p = sense_plan(m);
    reg_write_t w[8];
    size_t n = 0u;
    w[n].reg = IMU_CTRL3; w[n].val = 0x44u; n++; /* block data update, auto-increment */
    if (p.imu_odr_hz == 0u) {
        w[n].reg = IMU_CTRL1; w[n].val = 0u; n++;
        w[n].reg = IMU_CTRL2; w[n].val = 0u; n++;
        w[n].reg = IMU_FIFO_CTRL4; w[n].val = 0u; n++;
    } else {
        uint8_t c = odr_code(p.imu_odr_hz);
        uint8_t gc = p.gyro_on ? c : 0u;
        uint8_t op = p.gyro_on ? 0u : 4u; /* high-performance / low-power mode 1 */
        w[n].reg = IMU_CTRL8; w[n].val = 0x03u; n++; /* +-32 g */
        w[n].reg = IMU_CTRL6; w[n].val = 0x04u; n++; /* +-2000 dps */
        w[n].reg = IMU_CTRL1; w[n].val = (uint8_t)((op << 4) | c); n++;
        w[n].reg = IMU_CTRL2; w[n].val = gc; n++;
        w[n].reg = IMU_FIFO_CTRL1; w[n].val = (uint8_t)(p.imu_fifo_watermark_sets * (p.gyro_on ? 2u : 1u)); n++;
        w[n].reg = IMU_FIFO_CTRL3; w[n].val = (uint8_t)((gc << 4) | c); n++;
        w[n].reg = IMU_FIFO_CTRL4; w[n].val = 0x06u; n++; /* continuous mode */
    }
    if (n > cap) return 0u;
    memcpy(out, w, n * sizeof w[0]);
    return n;
}

/* 20 us per discharge, 32 averages, 4 zones + reference per chip; both chips convert in parallel */
const pcap_cfg_t PCAP_CFG = {20000u, 32u, 5u, 300u};

uint32_t pcap_cycle_us(const pcap_cfg_t *c)
{
    uint64_t ns = (uint64_t)c->cycle_ns_per_port * c->averages * c->ports_per_chip;
    return (uint32_t)(ns / 1000u) + c->overhead_us;
}

uint32_t pcap_aggregate_conv_per_s(uint32_t trigger_hz, uint32_t zones)
{
    return trigger_hz * zones;
}

int pcap_parse_ratios(const uint8_t *rx, size_t len, float ratio[4])
{
    if (len < 16u) return -1;
    for (size_t i = 0u; i < 4u; i++) {
        uint32_t v = (uint32_t)rx[4u * i] | ((uint32_t)rx[4u * i + 1u] << 8) |
                     ((uint32_t)rx[4u * i + 2u] << 16) | ((uint32_t)rx[4u * i + 3u] << 24);
        ratio[i] = (float)((double)v / 134217728.0); /* unsigned fixed point, 27 fractional bits */
    }
    return 0;
}

float zone_pressure_kpa(const zone_cal_t *c, float ratio, float temp_c)
{
    float dt = temp_c - 25.0f;
    float r0 = c->r0 * (1.0f + c->tc_r0 * dt);
    float g = c->gain * (1.0f + c->tc_gain * dt);
    float d = ratio - r0;
    float p = g * d + c->quad * d * d;
    return p > 0.0f ? p : 0.0f;
}

uint32_t crc32_upd(uint32_t crc, const uint8_t *d, size_t n)
{
    for (size_t i = 0u; i < n; i++) {
        crc ^= d[i];
        for (int b = 0; b < 8; b++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc;
}

uint32_t crc32_calc(const uint8_t *d, size_t n)
{
    return crc32_upd(0xFFFFFFFFu, d, n) ^ 0xFFFFFFFFu;
}

static void put32(uint8_t *b, uint32_t v)
{
    b[0] = (uint8_t)v; b[1] = (uint8_t)(v >> 8); b[2] = (uint8_t)(v >> 16); b[3] = (uint8_t)(v >> 24);
}

static uint32_t get32(const uint8_t *b)
{
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

/* Layout: 'ZCAL', version u16, sequence u32, 8 x 5 float32 (little-endian), CRC-32 */
size_t cal_serialize(const zone_cal_t cal[8], uint32_t seq, uint8_t *buf, size_t cap)
{
    if (cap < CAL_BYTES) return 0u;
    memcpy(buf, "ZCAL", 4u);
    buf[4] = 1u; buf[5] = 0u;
    put32(buf + 6, seq);
    size_t o = 10u;
    for (size_t z = 0u; z < 8u; z++) {
        const float f[5] = {cal[z].r0, cal[z].gain, cal[z].quad, cal[z].tc_r0, cal[z].tc_gain};
        memcpy(buf + o, f, sizeof f);
        o += sizeof f;
    }
    put32(buf + o, crc32_calc(buf, o));
    return o + 4u;
}

int cal_deserialize(const uint8_t *buf, size_t len, zone_cal_t cal[8], uint32_t *seq)
{
    if (len < CAL_BYTES || memcmp(buf, "ZCAL", 4u) != 0 || buf[4] != 1u) return -1;
    if (crc32_calc(buf, CAL_BYTES - 4u) != get32(buf + CAL_BYTES - 4u)) return -1;
    *seq = get32(buf + 6);
    size_t o = 10u;
    for (size_t z = 0u; z < 8u; z++) {
        float f[5];
        memcpy(f, buf + o, sizeof f);
        o += sizeof f;
        cal[z].r0 = f[0]; cal[z].gain = f[1]; cal[z].quad = f[2]; cal[z].tc_r0 = f[3]; cal[z].tc_gain = f[4];
    }
    return 0;
}
