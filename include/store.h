#ifndef STORE_H
#define STORE_H
#include <stdint.h>

/* REQ-00230: one summary record per minute of activity; 2048 records = 34 h */
typedef struct {
    uint32_t minute;
    uint16_t steps, cadence_x10, contact_ms, speed_cms;
    uint8_t strike, bal_heel, bal_fore, flags;
} store_rec_t;
#define STORE_CAP 2048u
typedef struct { store_rec_t rec[STORE_CAP]; uint32_t head, count; } store_t;

void store_init(store_t *s);
void store_push(store_t *s, const store_rec_t *r);
uint32_t store_count(const store_t *s);
int store_pop(store_t *s, store_rec_t *r);
uint16_t store_hours_x10(const store_t *s);

#endif
