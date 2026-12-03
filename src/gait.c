#include "gait.h"
#include <string.h>

#define ON_KPA 80.0f       /* summed load to start a contact */
#define OFF_KPA 40.0f      /* summed load to end it */
#define REGION_KPA 50.0f   /* region loaded */
#define STRIKE_GAP_MS 15.0f
#define HOT_KPA 700.0f

static const uint8_t REGION[8] = {0u, 0u, 1u, 1u, 2u, 2u, 2u, 2u};
static const int8_t SIDE[8] = {1, -1, 1, -1, 1, 0, -1, 1}; /* +1 medial, -1 lateral, 0 central */

uint8_t gait_zone_region(int z)
{
    return (z >= 0 && z < 8) ? REGION[z] : 255u;
}

void gait_init(gait_t *g)
{
    memset(g, 0, sizeof *g);
    for (int i = 0; i < 3; i++) g->t_first[i] = -1.0f;
}

void gait_imu_sample(gait_t *g, float a, float dt)
{
    if (!g->imu_on) { g->last_a = a; return; }
    double vn = g->v + 0.5 * (g->last_a + (double)a) * dt;
    g->x += 0.5 * (g->v + vn) * dt;
    g->v = vn;
    g->last_a = a;
    g->t_int += dt;
}

static void contact_start(gait_t *g, float t)
{
    if (g->imu_on && g->t_int > 0.2) {
        /* ZUPT: the foot is still at both contacts; remove linear velocity drift */
        g->stride_m = (float)(g->x - g->v * g->t_int * 0.5);
        g->stride_s = (float)g->t_int;
        g->stride_ok = 1;
    }
    g->v = 0.0; g->x = 0.0; g->t_int = 0.0; g->imu_on = 1;
    if (g->have_last) { g->stride_ms = t - g->t_on; g->cad_ok = g->stride_ms > 0.0f; }
    g->t_on = t; g->have_last = 1; g->in_contact = 1;
    for (int i = 0; i < 3; i++) { g->t_first[i] = -1.0f; g->imp[i] = 0.0; }
    for (int z = 0; z < 8; z++) g->peak[z] = 0.0f;
    g->med = 0.0; g->lat = 0.0;
}

static strike_t classify(const gait_t *g)
{
    float h = g->t_first[0], f = g->t_first[2];
    if (h < 0.0f && f < 0.0f) return g->t_first[1] >= 0.0f ? STRIKE_MIDFOOT : STRIKE_UNCLASSIFIED;
    if (f < 0.0f) return STRIKE_HEEL;
    if (h < 0.0f) return STRIKE_FOREFOOT;
    float d = f - h;
    if (d > STRIKE_GAP_MS) return STRIKE_HEEL;
    if (d < -STRIKE_GAP_MS) return STRIKE_FOREFOOT;
    return STRIKE_MIDFOOT;
}

static void finish(gait_t *g, float t_off, gait_step_t *o)
{
    memset(o, 0, sizeof *o);
    o->step_count = ++g->steps;
    o->t_contact_ms = (uint32_t)(g->t_on + 0.5f);
    o->contact_ms = t_off - g->t_on;
    o->cadence_spm = g->cad_ok ? 120000.0f / g->stride_ms : 0.0f;
    o->strike = classify(g);
    double tot = g->imp[0] + g->imp[1] + g->imp[2];
    for (int i = 0; i < 3; i++) o->balance_pct[i] = tot > 0.0 ? (float)(100.0 * g->imp[i] / tot) : 0.0f;
    double ml = g->med + g->lat;
    o->medial_lateral_pct = ml > 0.0 ? (float)(100.0 * (g->med - g->lat) / ml) : 0.0f;
    if (g->stride_ok && g->stride_s > 0.0f) {
        o->stride_valid = 1;
        o->stride_mm = g->stride_m * 1000.0f;
        o->speed_mps = g->stride_m / g->stride_s;
    }
    for (int z = 0; z < 8; z++) o->peak_kpa[z] = g->peak[z];
}

int gait_pressure_sample(gait_t *g, uint32_t t_ms, const float kpa[8], gait_step_t *out)
{
    float t = (float)t_ms, l = 0.0f;
    int done = 0;
    for (int z = 0; z < 8; z++) l += kpa[z] > 0.0f ? kpa[z] : 0.0f;
    if (!g->in_contact && l >= ON_KPA) {
        float tc = t;
        if (g->have_prev && l > g->prev_l) tc = g->prev_t + (ON_KPA - g->prev_l) / (l - g->prev_l) * (t - g->prev_t);
        contact_start(g, tc);
    }
    if (g->in_contact) {
        for (int z = 0; z < 8; z++) {
            float p = kpa[z] > 0.0f ? kpa[z] : 0.0f;
            uint8_t r = REGION[z];
            g->imp[r] += p;
            if (SIDE[z] > 0) g->med += p; else if (SIDE[z] < 0) g->lat += p;
            if (p > g->peak[z]) g->peak[z] = p;
            if (p >= REGION_KPA && g->t_first[r] < 0.0f) g->t_first[r] = t;
        }
        if (l < OFF_KPA) {
            float tc = t;
            if (g->have_prev && g->prev_l > l) tc = g->prev_t + (g->prev_l - OFF_KPA) / (g->prev_l - l) * (t - g->prev_t);
            finish(g, tc, out);
            g->in_contact = 0;
            done = 1;
        }
    }
    g->prev_t = t; g->prev_l = l; g->have_prev = 1;
    return done;
}

static int16_t clamp16(float v)
{
    if (!(v == v)) return 0;
    if (v > 32767.0f) return 32767;
    if (v < -32768.0f) return -32768;
    return (int16_t)v;
}

void coach_init(coach_t *c)
{
    memset(c, 0, sizeof *c);
}

static int emit(coach_t *c, uint32_t now, uint8_t ty, uint8_t sev, uint8_t zone, float val, coach_event_t *o)
{
    if (c->have[ty] && now - c->last_ms[ty] < COACH_GAP_MS) return 0;
    c->have[ty] = 1u; c->last_ms[ty] = now;
    o->type = ty; o->severity = sev; o->zone = zone; o->value_x10 = clamp16(val * 10.0f);
    return 1;
}

int coach_step(coach_t *c, uint32_t now, const gait_step_t *s, coach_event_t *o)
{
    int run = s->stride_valid && s->speed_mps > 2.0f;
    float cad = s->cadence_spm;
    float heel = s->peak_kpa[0] > s->peak_kpa[1] ? s->peak_kpa[0] : s->peak_kpa[1];
    int hz = -1;
    for (int z = 0; z < 8; z++) {
        if (s->peak_kpa[z] > HOT_KPA) { if (c->hot[z] < 255u) c->hot[z]++; } else c->hot[z] = 0u;
        if (c->hot[z] >= 5u && (hz < 0 || s->peak_kpa[z] > s->peak_kpa[hz])) hz = z;
    }
    if (s->strike == STRIKE_HEEL && heel > 650.0f && emit(c, now, EV_HEAVY_HEEL, 2u, 0u, heel, o)) return 1;
    if (run && s->strike == STRIKE_HEEL && cad > 0.0f && cad < 160.0f && emit(c, now, EV_OVERSTRIDE, 1u, 0u, cad, o)) return 1;
    if (run && cad > 0.0f && cad < 155.0f && emit(c, now, EV_CAD_LOW, 1u, 0u, cad, o)) return 1;
    if (run && cad > 200.0f && emit(c, now, EV_CAD_HIGH, 1u, 0u, cad, o)) return 1;
    if (run && s->contact_ms > 300.0f && emit(c, now, EV_LONG_CONTACT, 1u, 0u, s->contact_ms, o)) return 1;
    if (hz >= 0 && emit(c, now, EV_HOTSPOT, 2u, (uint8_t)(hz + 1), s->peak_kpa[hz], o)) return 1;
    return 0;
}

int coach_asymmetry(coach_t *c, uint32_t now, float l, float r, coach_event_t *o)
{
    float m = 0.5f * (l + r);
    if (m <= 0.0f) return 0;
    float d = (l > r ? l - r : r - l) / m * 100.0f;
    return d > 8.0f && emit(c, now, EV_ASYM, 1u, 0u, d, o);
}
