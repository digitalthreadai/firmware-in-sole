/* Payloads are checked against the generated INT-00001 codec (encode -> decode) */
#include "kt_test.h"
#include "payload.h"
#include "data_contract.h"
#include <string.h>

KT_TEST(test_REQ_00186_live_view_payload)
{
    uint8_t b[PAYLOAD_BUF];
    float kpa[8] = {120.0f, 110.5f, 30.0f, 25.0f, 450.0f, 400.0f, 300.0f, 250.0f};
    float a[3] = {1.5f, -0.25f, 9.0f}, g[3] = {700.0f, -14.0f, 0.0f};
    dc_live_view_t r;
    memset(b, 0, sizeof b);
    payload_live(b, 42u, 123456u, 1u, kpa, a, g);
    memset(&r, 0, sizeof r);
    dc_live_view_decode(b, &r);
    KT_ASSERT_EQ(r.seq, 42u);
    KT_ASSERT_EQ(r.time_ms, 123456u);
    KT_ASSERT_EQ(r.side, 1u);
    KT_ASSERT_EQ(r.zone_pressure[0], 1200u);
    KT_ASSERT_EQ(r.zone_pressure[1], 1105u);
    KT_ASSERT_EQ(r.accel[1], -250);
    KT_ASSERT_EQ(r.gyro[0], 10000);
}

KT_TEST(test_REQ_00192_step_metrics_payload)
{
    uint8_t b[PAYLOAD_BUF];
    gait_step_t s;
    dc_step_metrics_t r;
    memset(&s, 0, sizeof s);
    s.step_count = 512u; s.t_contact_ms = 90000u; s.cadence_spm = 170.0f; s.contact_ms = 221.0f;
    s.strike = STRIKE_FOREFOOT; s.balance_pct[0] = 20.0f; s.balance_pct[1] = 30.0f; s.balance_pct[2] = 50.0f;
    s.medial_lateral_pct = -12.0f; s.speed_mps = 3.52f; s.stride_mm = 2480.0f; s.stride_valid = 1;
    memset(b, 0, sizeof b);
    payload_step(b, 0u, &s);
    memset(&r, 0, sizeof r);
    dc_step_metrics_decode(b, &r);
    KT_ASSERT_EQ(r.step_count, 512u);
    KT_ASSERT_EQ(r.cadence, 1700u);
    KT_ASSERT_EQ(r.contact_time, 221u);
    KT_ASSERT_EQ(r.foot_strike, 2u);
    KT_ASSERT_EQ(r.pressure_balance[2], 100u);
    KT_ASSERT_EQ(r.medial_lateral, -12);
    KT_ASSERT_EQ(r.speed, 352u);
    KT_ASSERT_EQ(r.stride_length, 2480u);
}

KT_TEST(test_REQ_00216_device_state_payload)
{
    uint8_t b[PAYLOAD_BUF];
    dc_device_state_t r;
    memset(b, 0, sizeof b);
    payload_state(b, 1u, 2u, 3550u, 1u, 240u);
    memset(&r, 0, sizeof r);
    dc_device_state_decode(b, &r);
    KT_ASSERT_EQ(r.charge_state, 1u);
    KT_ASSERT_EQ(r.power_mode, 2u);
    KT_ASSERT_EQ(r.battery_voltage, 3550u);
    KT_ASSERT_EQ(r.low_battery, 1u);
    KT_ASSERT_EQ(r.stored_hours, 240u);
}
