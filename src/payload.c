#include "payload.h"
#include "data_contract.h"
#include <string.h>

static uint16_t u16c(float v)
{
    if (!(v > 0.0f)) return 0u;
    if (v > 65535.0f) return 65535u;
    return (uint16_t)(v + 0.5f);
}

static uint8_t u8c(float v)
{
    if (!(v > 0.0f)) return 0u;
    if (v > 255.0f) return 255u;
    return (uint8_t)(v + 0.5f);
}

static int16_t i16c(float v)
{
    if (!(v == v)) return 0;
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
}

void payload_live(uint8_t *buf, uint16_t seq, uint32_t t, uint8_t side, const float kpa[8], const float a[3], const float g[3])
{
    dc_live_view_t r;
    memset(&r, 0, sizeof r);
    r.seq = seq; r.time_ms = t; r.side = side;
    for (int i = 0; i < 8; i++) r.zone_pressure[i] = u16c(kpa[i] / 0.1f);
    for (int i = 0; i < 3; i++) { r.accel[i] = i16c(a[i] / 0.001f); r.gyro[i] = i16c(g[i] / 0.07f); }
    (void)dc_live_view_encode(&r, buf);
}

void payload_step(uint8_t *buf, uint8_t side, const gait_step_t *s)
{
    dc_step_metrics_t r;
    memset(&r, 0, sizeof r);
    r.step_count = s->step_count; r.time_ms = s->t_contact_ms; r.side = side;
    r.cadence = u16c(s->cadence_spm / 0.1f);
    r.contact_time = u16c(s->contact_ms);
    r.foot_strike = (uint8_t)s->strike;
    for (int i = 0; i < 3; i++) r.pressure_balance[i] = u8c(s->balance_pct[i] / 0.5f);
    float ml = s->medial_lateral_pct;
    r.medial_lateral = (int8_t)(ml > 100.0f ? 100 : ml < -100.0f ? -100 : (int)ml);
    r.speed = u16c(s->speed_mps / 0.01f);
    r.stride_length = u16c(s->stride_mm);
    (void)dc_step_metrics_encode(&r, buf);
}

void payload_state(uint8_t *buf, uint8_t charge, uint8_t mode, uint16_t mv, uint8_t low, uint16_t hours_x10)
{
    dc_device_state_t r;
    memset(&r, 0, sizeof r);
    r.charge_state = charge; r.power_mode = mode; r.battery_voltage = mv;
    r.low_battery = low; r.stored_hours = hours_x10; r.reserved = 0u;
    (void)dc_device_state_encode(&r, buf);
}

void payload_coach(uint8_t *buf, uint32_t t, uint8_t side, const coach_event_t *e)
{
    dc_coaching_event_t r;
    memset(&r, 0, sizeof r);
    r.time_ms = t; r.side = side; r.event_type = e->type; r.severity = e->severity;
    r.zone = e->zone; r.metric_value = e->value_x10;
    (void)dc_coaching_event_encode(&r, buf);
}

void payload_battery(uint8_t *buf, uint8_t soc)
{
    dc_battery_level_t r;
    memset(&r, 0, sizeof r);
    r.level = soc;
    (void)dc_battery_level_encode(&r, buf);
}

void payload_command(const uint8_t *buf, uint8_t *cmd, uint32_t *t)
{
    dc_session_control_t r;
    memset(&r, 0, sizeof r);
    dc_session_control_decode(buf, &r);
    *cmd = r.command; *t = r.time_ms;
}
