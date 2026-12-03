#include "kt_test.h"
#include "sense.h"
#include <math.h>
#include <string.h>

static int find(const reg_write_t *w, size_t n, uint8_t reg)
{
    for (size_t i = 0u; i < n; i++) if (w[i].reg == reg) return (int)i;
    return -1;
}

KT_TEST(test_REQ_00186_session_pressure_rate)
{
    sample_plan_t p = sense_plan(MODE_SESSION);
    KT_ASSERT(p.pressure_hz >= 200u);
    KT_ASSERT(1000000u / pcap_cycle_us(&PCAP_CFG) >= p.pressure_hz);
}

KT_TEST(test_REQ_00189_session_motion_rate)
{
    sample_plan_t p = sense_plan(MODE_SESSION);
    KT_ASSERT(p.imu_odr_hz >= 400u);
    KT_ASSERT(p.gyro_on);
}

KT_TEST(test_REQ_00250_imu_odr_registers)
{
    reg_write_t w[8];
    size_t n = imu_config(MODE_SESSION, w, 8u);
    KT_ASSERT(n > 0u);
    int a = find(w, n, 0x10u), g = find(w, n, 0x11u), f = find(w, n, 0x09u), fs = find(w, n, 0x17u), gs = find(w, n, 0x15u);
    KT_ASSERT(a >= 0 && g >= 0 && f >= 0 && fs >= 0 && gs >= 0);
    KT_ASSERT(imu_odr_hz_from_code((uint8_t)(w[a].val & 0x0Fu)) >= 400u);
    KT_ASSERT(imu_odr_hz_from_code((uint8_t)(w[g].val & 0x0Fu)) >= 400u);
    KT_ASSERT(imu_odr_hz_from_code((uint8_t)(w[f].val & 0x0Fu)) >= 400u);
    KT_ASSERT(imu_odr_hz_from_code((uint8_t)(w[f].val >> 4)) >= 400u);
    KT_ASSERT_EQ(w[fs].val & 0x03u, 0x03u);
    KT_ASSERT_EQ(w[gs].val & 0x0Fu, 0x04u);
}

KT_TEST(test_REQ_00251_fifo_holds_20ms)
{
    sample_plan_t p = sense_plan(MODE_SESSION);
    KT_ASSERT(p.imu_fifo_watermark_sets * 1000u >= 20u * p.imu_odr_hz);
    KT_ASSERT(p.imu_fifo_watermark_sets * 2u <= IMU_FIFO_HW_WORDS);
}

KT_TEST(test_REQ_00245_aggregate_rate)
{
    KT_ASSERT(pcap_aggregate_conv_per_s(sense_plan(MODE_SESSION).pressure_hz, 8u) >= 1600u);
    KT_ASSERT(8u * 1000000u / pcap_cycle_us(&PCAP_CFG) >= 1600u);
}

KT_TEST(test_REQ_00246_cycle_time)
{
    KT_ASSERT(pcap_cycle_us(&PCAP_CFG) <= 4500u);
}

KT_TEST(test_REQ_00246_parse_result_registers)
{
    uint8_t rx[16];
    float r[4];
    memset(rx, 0, sizeof rx);
    rx[3] = 0x08u; /* 1.0 in unsigned Q5.27 */
    rx[7] = 0x10u; /* 2.0 */
    KT_ASSERT_EQ(pcap_parse_ratios(rx, 16u, r), 0);
    KT_ASSERT_NEAR(r[0], 1.0f, 1e-6);
    KT_ASSERT_NEAR(r[1], 2.0f, 1e-6);
    KT_ASSERT_EQ(pcap_parse_ratios(rx, 8u, r), -1);
}

/* Synthetic sensor model (not measured): offset and gain drift with temperature */
static double forward_ratio(const zone_cal_t *c, double p, double t)
{
    double dt = t - 25.0, r0 = c->r0 * (1.0 + c->tc_r0 * dt), g = c->gain * (1.0 + c->tc_gain * dt);
    double d = (-g + sqrt(g * g + 4.0 * c->quad * p)) / (2.0 * c->quad);
    return r0 + d;
}

KT_TEST(test_REQ_00243_temperature_compensation)
{
    zone_cal_t c = {1.0f, 2000.0f, -500.0f, 0.002f, -0.003f};
    zone_cal_t nc = c;
    nc.tc_r0 = 0.0f; nc.tc_gain = 0.0f;
    double worst = 0.0, worst_nc = 0.0;
    for (int t = 20; t <= 40; t++) {
        for (int p = 50; p <= 1000; p += 50) {
            float ratio = (float)forward_ratio(&c, (double)p, (double)t);
            double e = fabs((double)zone_pressure_kpa(&c, ratio, (float)t) - p) / p;
            double en = fabs((double)zone_pressure_kpa(&nc, ratio, (float)t) - p) / p;
            if (e > worst) worst = e;
            if (en > worst_nc) worst_nc = en;
        }
    }
    KT_ASSERT(worst <= 0.02);
    KT_ASSERT(worst_nc > 0.02); /* the check discriminates: no compensation fails */
}

KT_TEST(test_REQ_00243_calibration_storage)
{
    zone_cal_t in[8], out[8];
    uint8_t b[CAL_BYTES];
    uint32_t seq = 0u;
    for (int z = 0; z < 8; z++) { in[z].r0 = 1.0f + 0.01f * (float)z; in[z].gain = 1900.0f + (float)z; in[z].quad = -400.0f; in[z].tc_r0 = 0.002f; in[z].tc_gain = -0.003f; }
    KT_ASSERT_EQ(cal_serialize(in, 7u, b, sizeof b), CAL_BYTES);
    KT_ASSERT_EQ(cal_deserialize(b, sizeof b, out, &seq), 0);
    KT_ASSERT_EQ(seq, 7u);
    KT_ASSERT(memcmp(in, out, sizeof in) == 0);
    b[40] ^= 0x01u;
    KT_ASSERT_EQ(cal_deserialize(b, sizeof b, out, &seq), -1);
}
