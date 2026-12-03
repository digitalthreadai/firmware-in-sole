#include "kt_test.h"
#include "link.h"
#include "store.h"
#include "sense.h"
#include <string.h>

static store_t st;

KT_TEST(test_REQ_00230_offline_24h)
{
    store_rec_t r, o;
    store_init(&st);
    memset(&r, 0, sizeof r);
    for (uint32_t m = 0u; m < 24u * 60u; m++) { r.minute = m; r.steps = 80u; store_push(&st, &r); }
    KT_ASSERT_EQ(store_count(&st), 1440u);
    KT_ASSERT(store_hours_x10(&st) >= 240u);
    KT_ASSERT(store_pop(&st, &o));
    KT_ASSERT_EQ(o.minute, 0u); /* nothing lost, oldest first */
    for (uint32_t m = 0u; m < STORE_CAP + 10u; m++) { r.minute = 100000u + m; store_push(&st, &r); }
    KT_ASSERT_EQ(store_count(&st), STORE_CAP);
}

KT_TEST(test_REQ_00233_pairing_within_60s)
{
    pair_t p;
    pair_open(&p, 1000u);
    KT_ASSERT(link_pairing_budget_ms(2u) <= 60000u);
    KT_ASSERT_EQ(pair_adv_interval_ms(&p), 30u);
    pair_tick(&p, 1000u + LINK_PAIR_WINDOW_MS - 1u);
    KT_ASSERT(p.open);
    pair_tick(&p, 1000u + LINK_PAIR_WINDOW_MS);
    KT_ASSERT(!p.open);
}

KT_TEST(test_REQ_00234_left_right_alignment)
{
    /* Synthetic: crystals at +20 / -20 ppm, phone sets the clock every 10 s with +-0.5 ms jitter */
    sync_clock_t l, r;
    double worst = 0.0;
    clk_init(&l); clk_init(&r);
    uint32_t seed = 7u;
    for (int k = 0; k <= 180; k++) {
        double tref = 10000.0 * k;
        seed = seed * 1103515245u + 12345u; double jl = ((double)(seed >> 16 & 0x3FF) / 1023.0 - 0.5);
        seed = seed * 1103515245u + 12345u; double jr = ((double)(seed >> 16 & 0x3FF) / 1023.0 - 0.5);
        clk_set(&l, tref * 1.00002, tref + jl);
        clk_set(&r, tref * 0.99998, tref + jr);
        for (double dt = 0.0; dt < 10000.0; dt += 1000.0) {
            double t = tref + dt;
            double d = clk_now(&l, t * 1.00002) - clk_now(&r, t * 0.99998);
            if (d < 0.0) d = -d;
            if (d > worst) worst = d;
        }
    }
    KT_ASSERT(worst <= 2.0);
}

KT_TEST(test_REQ_00235_encryption_required)
{
    KT_ASSERT(link_may_send(1, 16, 1));
    KT_ASSERT(!link_may_send(0, 16, 1));
    KT_ASSERT(!link_may_send(1, 7, 1));
    KT_ASSERT(!link_may_send(1, 16, 0));
}

KT_TEST(test_REQ_00236_update_within_10min)
{
    static uint8_t img[4096];
    dfu_t d;
    memset(&d, 0, sizeof d);
    for (size_t i = 0u; i < sizeof img; i++) img[i] = (uint8_t)(i * 7u);
    dfu_start(&d, sizeof img, crc32_calc(img, sizeof img), 0u);
    for (uint32_t o = 0u; o < sizeof img; o += 244u) dfu_chunk(&d, img + o, (uint32_t)(sizeof img - o < 244u ? sizeof img - o : 244u), o);
    dfu_finish(&d, 5000u);
    KT_ASSERT_EQ(d.st, DFU_PENDING_BOOT);
    KT_ASSERT_EQ(d.active_bank, 1u);
    dfu_boot_confirm(&d);
    KT_ASSERT_EQ(d.st, DFU_CONFIRMED);
    /* worst case: 480 KB image at a pessimistic 1.5 kB/s */
    KT_ASSERT(dfu_install_time_ms(480u * 1024u, 1500u) <= 600000u);
}

KT_TEST(test_REQ_00237_interrupted_update_restores)
{
    uint8_t chunk[244];
    dfu_t d;
    memset(chunk, 0x5A, sizeof chunk);
    memset(&d, 0, sizeof d);
    dfu_start(&d, 100000u, 0u, 1000u);
    for (uint32_t t = 1000u; t < 50000u; t += 1000u) dfu_chunk(&d, chunk, sizeof chunk, t);
    uint32_t last = d.last_rx_ms;
    for (uint32_t t = last; d.st == DFU_RECEIVING && t < last + 120000u; t += 100u) dfu_tick(&d, t);
    KT_ASSERT_EQ(d.st, DFU_REVERTED);
    KT_ASSERT_EQ(d.active_bank, 0u);
    KT_ASSERT(d.restored_ms - last <= 60000u);
    /* new image boots but never confirms: swap back */
    memset(&d, 0, sizeof d);
    dfu_start(&d, sizeof chunk, crc32_calc(chunk, sizeof chunk), 0u);
    dfu_chunk(&d, chunk, sizeof chunk, 10u);
    dfu_finish(&d, 100u);
    uint32_t boot = d.boot_ms;
    for (uint32_t t = boot; d.st == DFU_PENDING_BOOT && t < boot + 120000u; t += 100u) dfu_tick(&d, t);
    KT_ASSERT_EQ(d.st, DFU_REVERTED);
    KT_ASSERT_EQ(d.active_bank, 0u);
    KT_ASSERT(d.restored_ms - boot <= 60000u);
    /* corrupt image is refused before boot */
    memset(&d, 0, sizeof d);
    dfu_start(&d, sizeof chunk, 0xDEADBEEFu, 0u);
    dfu_chunk(&d, chunk, sizeof chunk, 10u);
    dfu_finish(&d, 100u);
    KT_ASSERT_EQ(d.st, DFU_REVERTED);
    KT_ASSERT_EQ(d.active_bank, 0u);
}
