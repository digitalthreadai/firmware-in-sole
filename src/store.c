#include "store.h"
#include <string.h>

void store_init(store_t *s)
{
    memset(s, 0, sizeof *s);
}

void store_push(store_t *s, const store_rec_t *r)
{
    uint32_t idx = (s->head + s->count) % STORE_CAP;
    s->rec[idx] = *r;
    if (s->count < STORE_CAP) s->count++;
    else s->head = (s->head + 1u) % STORE_CAP; /* overwrite the oldest */
}

uint32_t store_count(const store_t *s)
{
    return s->count;
}

int store_pop(store_t *s, store_rec_t *r)
{
    if (s->count == 0u) return 0;
    *r = s->rec[s->head];
    s->head = (s->head + 1u) % STORE_CAP;
    s->count--;
    return 1;
}

uint16_t store_hours_x10(const store_t *s)
{
    return (uint16_t)(s->count / 6u);
}
