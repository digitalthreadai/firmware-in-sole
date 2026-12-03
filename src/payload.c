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
    dc_liveView_t r;
    memset(&r, 0, sizeof r);
    r.seq = seq; r.timeMs = t; r.side = side;
    for (int i = 0; i < 8; i++) r.zonePressure[i] = u16c(kpa[i] / 0.1f);
    for (int i = 0; i < 3; i++) { r.accel[i] = i16c(a[i] / 0.001f); r.gyro[i] = i16c(g[i] / 0.07f); }
    (void)dc_liveView_encode(&r, buf);
}

void payload_step(uint8_t *buf, uint8_t side, const gait_step_t *s)
{
    dc_stepMetrics_t r;
    memset(&r, 0, sizeof r);
    r.stepCount = s->step_count; r.timeMs = s->t_contact_ms; r.side = side;
    r.cadence = u16c(s->cadence_spm / 0.1f);
    r.contactTime = u16c(s->contact_ms);
    r.footStrike = (uint8_t)s->strike;
    for (int i = 0; i < 3; i++) r.pressureBalance[i] = u8c(s->balance_pct[i] / 0.5f);
    float ml = s->medial_lateral_pct;
    r.medialLateral = (int8_t)(ml > 100.0f ? 100 : ml < -100.0f ? -100 : (int)ml);
    r.speed = u16c(s->speed_mps / 0.01f);
    r.strideLength = u16c(s->stride_mm);
    (void)dc_stepMetrics_encode(&r, buf);
}

void payload_state(uint8_t *buf, uint8_t charge, uint8_t mode, uint16_t mv, uint8_t low, uint16_t hours_x10)
{
    dc_deviceState_t r;
    memset(&r, 0, sizeof r);
    r.chargeState = charge; r.powerMode = mode; r.batteryVoltage = mv;
    r.lowBattery = low; r.storedHours = hours_x10; r.reserved = 0u;
    (void)dc_deviceState_encode(&r, buf);
}

void payload_coach(uint8_t *buf, uint32_t t, uint8_t side, const coach_event_t *e)
{
    dc_coachingEvent_t r;
    memset(&r, 0, sizeof r);
    r.timeMs = t; r.side = side; r.eventType = e->type; r.severity = e->severity;
    r.zone = e->zone; r.metricValue = e->value_x10;
    (void)dc_coachingEvent_encode(&r, buf);
}

void payload_battery(uint8_t *buf, uint8_t soc)
{
    dc_batteryLevel_t r;
    memset(&r, 0, sizeof r);
    r.level = soc;
    (void)dc_batteryLevel_encode(&r, buf);
}

void payload_command(const uint8_t *buf, uint8_t *cmd, uint32_t *t)
{
    dc_sessionControl_t r;
    memset(&r, 0, sizeof r);
    (void)dc_sessionControl_decode(buf, &r);
    *cmd = r.command; *t = r.timeMs;
}
