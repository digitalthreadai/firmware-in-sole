#ifndef GAIT_H
#define GAIT_H
#include <stdint.h>

/* Zones (REQ-00190): 1-2 heel, 3-4 midfoot, 5-7 forefoot, 8 big toe; index = zone - 1 */
typedef enum { STRIKE_HEEL = 0, STRIKE_MIDFOOT = 1, STRIKE_FOREFOOT = 2, STRIKE_UNCLASSIFIED = 3 } strike_t;

typedef struct {
    uint32_t step_count;
    uint32_t t_contact_ms;
    float cadence_spm;      /* both feet, from the last stride */
    float contact_ms;
    strike_t strike;
    float balance_pct[3];   /* heel, midfoot, forefoot */
    float medial_lateral_pct;
    float speed_mps;
    float stride_mm;
    int stride_valid;
    float peak_kpa[8];
} gait_step_t;

typedef struct {
    int in_contact, have_prev, have_last, cad_ok, stride_ok, imu_on;
    float prev_t, prev_l, t_on, stride_ms, stride_m, stride_s;
    float t_first[3], peak[8];
    double imp[3], med, lat, v, x, t_int, last_a;
    uint32_t steps;
} gait_t;

void gait_init(gait_t *g);
uint8_t gait_zone_region(int zone_index);
/* One 8-zone pressure sample; returns 1 when a step (toe-off) completes and fills out */
int gait_pressure_sample(gait_t *g, uint32_t t_ms, const float kpa[8], gait_step_t *out);
/* Forward horizontal acceleration, m/s^2, gravity removed */
void gait_imu_sample(gait_t *g, float fwd_mps2, float dt_s);

/* Coaching events (feed the app's tips, REQ-00228) */
typedef enum {
    EV_HEAVY_HEEL = 0, EV_OVERSTRIDE = 1, EV_CAD_LOW = 2, EV_CAD_HIGH = 3,
    EV_ASYM = 4, EV_LONG_CONTACT = 5, EV_HOTSPOT = 6, EV_SUMMARY = 7
} coach_type_t;
typedef struct { uint8_t type, severity, zone; int16_t value_x10; } coach_event_t;
typedef struct { uint32_t last_ms[8]; uint8_t have[8]; uint8_t hot[8]; } coach_t;
#define COACH_GAP_MS 60000u
void coach_init(coach_t *c);
int coach_step(coach_t *c, uint32_t now_ms, const gait_step_t *s, coach_event_t *out);
int coach_asymmetry(coach_t *c, uint32_t now_ms, float contact_l, float contact_r, coach_event_t *out);

#endif
