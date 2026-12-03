/* Gait metrics against SYNTHETIC traces (not measured): trapezoidal heel/forefoot
 * pressure roll-over at 200 Hz, half-sine swing acceleration at 400 Hz with a
 * constant bias, deterministic noise. References come from the generator itself. */
#include "kt_test.h"
#include "gait.h"
#include <math.h>
#include <string.h>

static uint32_t lcg = 12345u;
static float noise(float amp)
{
    lcg = lcg * 1664525u + 1013904223u;
    return amp * ((float)(lcg >> 8) / 16777216.0f * 2.0f - 1.0f);
}

static float trap(float t, float a, float b, float pk)
{
    const float r = 10.0f;
    if (t <= a || t >= b) return 0.0f;
    if (t < a + r) return pk * (t - a) / r;
    if (t > b - r) return pk * (b - t) / r;
    return pk;
}

typedef struct { uint32_t stance, stride; int strike; float heel_pk, fore_pk, acc, bias; } gen_t;

static int run_stride(gait_t *g, uint32_t *t0, const gen_t *s, gait_step_t *out)
{
    int got = 0;
    float S = (float)s->stance, ha, hb, fa, fb, hpk = s->heel_pk;
    if (s->strike == STRIKE_HEEL) { ha = 0.0f; hb = 0.65f * S; fa = 0.35f * S; fb = S; }
    else if (s->strike == STRIKE_FOREFOOT) { fa = 0.0f; fb = S; ha = 0.40f * S; hb = 0.75f * S; hpk *= 0.4f; }
    else { ha = 0.0f; hb = 0.6f * S; fa = 0.0f; fb = S; }
    float ts = (float)(s->stride - s->stance);
    for (uint32_t k = 0u; k < s->stride; k += 5u) {
        float tt = (float)k, kpa[8];
        float h = trap(tt, ha, hb, hpk), f = trap(tt, fa, fb, s->fore_pk);
        kpa[0] = h; kpa[1] = 0.9f * h; kpa[2] = 0.25f * (h + f); kpa[3] = 0.2f * (h + f);
        kpa[4] = f; kpa[5] = 0.9f * f; kpa[6] = 0.7f * f; kpa[7] = 0.6f * f;
        for (int z = 0; z < 8; z++) { kpa[z] += noise(4.0f); if (kpa[z] < 0.0f) kpa[z] = 0.0f; }
        if (gait_pressure_sample(g, *t0 + k, kpa, out)) got = 1;
        for (int j = 0; j < 2; j++) {
            float ti = tt + 2.5f * (float)j, a = s->bias;
            if (ti >= S) a += s->acc * (float)sin(6.283185307 * (double)(ti - S) / (double)ts);
            gait_imu_sample(g, a, 0.0025f);
        }
    }
    *t0 += s->stride;
    return got;
}

static double stride_ref_m(const gen_t *s)
{
    double ts = (double)(s->stride - s->stance) / 1000.0;
    return (double)s->acc * ts * ts / 6.283185307;
}

static const gen_t RUN = {220u, 706u, STRIKE_HEEL, 400.0f, 450.0f, 66.5f, 0.3f};
static const gen_t WALK = {650u, 1091u, STRIKE_HEEL, 300.0f, 300.0f, 25.0f, 0.2f};

KT_TEST(test_REQ_00191_step_count)
{
    gait_t g; gait_step_t s; uint32_t t = 1000u, n = 0u;
    gait_init(&g);
    for (int i = 0; i < 1000; i++) n += (uint32_t)run_stride(&g, &t, (i % 3) ? &RUN : &WALK, &s);
    KT_ASSERT(n >= 990u && n <= 1010u);
    KT_ASSERT(s.step_count >= 990u && s.step_count <= 1010u);
}

KT_TEST(test_REQ_00192_cadence)
{
    const gen_t *cases[2] = {&RUN, &WALK};
    for (int c = 0; c < 2; c++) {
        gait_t g; gait_step_t s; uint32_t t = 1000u;
        gait_init(&g);
        for (int i = 0; i < 20; i++) {
            if (run_stride(&g, &t, cases[c], &s) && i > 0) KT_ASSERT_NEAR(s.cadence_spm, 120000.0 / (double)cases[c]->stride, 2.0);
        }
    }
}

KT_TEST(test_REQ_00193_contact_time)
{
    const gen_t *cases[2] = {&RUN, &WALK};
    for (int c = 0; c < 2; c++) {
        gait_t g; gait_step_t s; uint32_t t = 1000u;
        gait_init(&g);
        for (int i = 0; i < 20; i++) {
            if (run_stride(&g, &t, cases[c], &s)) KT_ASSERT_NEAR(s.contact_ms, (double)cases[c]->stance, 10.0);
        }
    }
}

KT_TEST(test_REQ_00194_foot_strike)
{
    int agree = 0, total = 0;
    for (int k = 0; k < 3; k++) {
        gen_t gk = RUN; gait_t g; gait_step_t s; uint32_t t = 1000u;
        gk.strike = k;
        gait_init(&g);
        for (int i = 0; i < 30; i++) {
            if (run_stride(&g, &t, &gk, &s)) { total++; if ((int)s.strike == k) agree++; }
        }
    }
    KT_ASSERT(total == 90);
    KT_ASSERT(agree * 100 >= total * 90);
}

KT_TEST(test_REQ_00195_speed)
{
    const gen_t *cases[2] = {&RUN, &WALK};
    for (int c = 0; c < 2; c++) {
        gait_t g; gait_step_t s; uint32_t t = 1000u;
        double ref = stride_ref_m(cases[c]) / ((double)cases[c]->stride / 1000.0);
        gait_init(&g);
        for (int i = 0; i < 20; i++) {
            if (run_stride(&g, &t, cases[c], &s) && s.stride_valid) KT_ASSERT_NEAR(s.speed_mps, ref, 0.05 * ref);
        }
        KT_ASSERT(s.stride_valid);
    }
}

KT_TEST(test_REQ_00196_stride_length)
{
    const gen_t *cases[2] = {&RUN, &WALK};
    for (int c = 0; c < 2; c++) {
        gait_t g; gait_step_t s; uint32_t t = 1000u;
        double ref = stride_ref_m(cases[c]) * 1000.0;
        gait_init(&g);
        for (int i = 0; i < 20; i++) {
            if (run_stride(&g, &t, cases[c], &s) && s.stride_valid) KT_ASSERT_NEAR(s.stride_mm, ref, 0.05 * ref);
        }
    }
}

KT_TEST(test_REQ_00190_zone_layout_and_balance)
{
    int count[3] = {0, 0, 0};
    for (int z = 0; z < 8; z++) count[gait_zone_region(z)]++;
    KT_ASSERT_EQ(count[0], 2);
    KT_ASSERT_EQ(count[1], 2);
    KT_ASSERT_EQ(count[2], 4); /* 3 forefoot + big toe */
    KT_ASSERT_EQ(gait_zone_region(7), 2u);
    gait_t g; gait_step_t s; float on[8], off[8]; int done = 0;
    gait_init(&g);
    for (int z = 0; z < 8; z++) { on[z] = 100.0f; off[z] = 0.0f; }
    for (uint32_t k = 0u; k < 40u; k++) done |= gait_pressure_sample(&g, k * 5u, on, &s);
    done |= gait_pressure_sample(&g, 200u, off, &s);
    KT_ASSERT(done);
    KT_ASSERT_NEAR(s.balance_pct[0], 25.0, 0.01);
    KT_ASSERT_NEAR(s.balance_pct[1], 25.0, 0.01);
    KT_ASSERT_NEAR(s.balance_pct[2], 50.0, 0.01);
    KT_ASSERT_NEAR(s.medial_lateral_pct, 100.0 * (4.0 - 3.0) / 7.0, 0.01);
}

KT_TEST(test_REQ_00228_coaching_events)
{
    coach_t c; coach_event_t e; gait_step_t s;
    coach_init(&c);
    memset(&s, 0, sizeof s);
    s.stride_valid = 1; s.speed_mps = 3.0f; s.cadence_spm = 150.0f; s.contact_ms = 240.0f; s.strike = STRIKE_MIDFOOT;
    KT_ASSERT(coach_step(&c, 1000u, &s, &e));
    KT_ASSERT_EQ(e.type, EV_CAD_LOW);
    KT_ASSERT_EQ(e.value_x10, 1500);
    KT_ASSERT(!coach_step(&c, 2000u, &s, &e)); /* rate limited */
    KT_ASSERT(coach_step(&c, 1000u + COACH_GAP_MS, &s, &e));
    coach_init(&c);
    s.cadence_spm = 175.0f; s.peak_kpa[4] = 800.0f;
    int hot = 0;
    for (int i = 0; i < 5; i++) if (coach_step(&c, 1000u + (uint32_t)i * 400u, &s, &e)) { hot = 1; KT_ASSERT_EQ(e.type, EV_HOTSPOT); KT_ASSERT_EQ(e.zone, 5); }
    KT_ASSERT(hot);
    KT_ASSERT(coach_asymmetry(&c, 5000u, 240.0f, 270.0f, &e));
    KT_ASSERT_EQ(e.type, EV_ASYM);
}
