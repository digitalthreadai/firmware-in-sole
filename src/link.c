#include "link.h"
#include "sense.h"
#include <string.h>

int link_may_send(int encrypted, int key_bytes, int lesc)
{
    return encrypted && lesc && key_bytes >= 16;
}

void pair_open(pair_t *p, uint32_t now) { p->open = 1; p->t0 = now; }

void pair_tick(pair_t *p, uint32_t now)
{
    if (p->open && now - p->t0 >= LINK_PAIR_WINDOW_MS) p->open = 0;
}

uint32_t pair_adv_interval_ms(const pair_t *p) { return p->open ? 30u : 1000u; }

uint32_t link_pairing_budget_ms(uint32_t soles)
{
    return soles * (LINK_DISCOVERY_MS + LINK_PAIR_HANDSHAKE_MS);
}

void clk_init(sync_clock_t *c)
{
    memset(c, 0, sizeof *c);
    c->rate = 1.0;
}

void clk_set(sync_clock_t *c, double local, double ref)
{
    if (c->n == 0u) { c->l0 = local; c->r0 = ref; c->rate = 1.0; }
    else if (local - c->l0 > 5000.0) c->rate = (ref - c->r0) / (local - c->l0);
    c->ll = local; c->lr = ref; c->n++;
}

double clk_now(const sync_clock_t *c, double local)
{
    if (c->n == 0u) return local;
    return c->lr + (local - c->ll) * c->rate;
}

void dfu_start(dfu_t *d, uint32_t size, uint32_t crc, uint32_t now)
{
    d->st = DFU_RECEIVING; d->size = size; d->got = 0u; d->crc_expect = crc;
    d->crc = 0xFFFFFFFFu; d->last_rx_ms = now;
}

void dfu_chunk(dfu_t *d, const uint8_t *b, uint32_t n, uint32_t now)
{
    if (d->st != DFU_RECEIVING) return;
    if (n > d->size - d->got) n = d->size - d->got;
    d->crc = crc32_upd(d->crc, b, n);
    d->got += n;
    d->last_rx_ms = now;
}

void dfu_finish(dfu_t *d, uint32_t now)
{
    if (d->st != DFU_RECEIVING) return;
    if (d->got == d->size && (d->crc ^ 0xFFFFFFFFu) == d->crc_expect) {
        d->st = DFU_PENDING_BOOT; d->active_bank ^= 1u; d->boot_ms = now;
    } else {
        d->st = DFU_REVERTED; d->restored_ms = now; /* running bank never touched */
    }
}

void dfu_tick(dfu_t *d, uint32_t now)
{
    if (d->st == DFU_RECEIVING && now - d->last_rx_ms >= DFU_IDLE_TIMEOUT_MS) {
        d->st = DFU_REVERTED; d->restored_ms = now + DFU_REBOOT_MS;
    } else if (d->st == DFU_PENDING_BOOT && now - d->boot_ms >= DFU_BOOT_CONFIRM_MS) {
        d->active_bank ^= 1u; d->st = DFU_REVERTED;
        d->restored_ms = now + DFU_REBOOT_MS + DFU_COPY_MS;
    }
}

void dfu_boot_confirm(dfu_t *d)
{
    if (d->st == DFU_PENDING_BOOT) d->st = DFU_CONFIRMED;
}

uint32_t dfu_install_time_ms(uint32_t bytes, uint32_t bps)
{
    if (bps == 0u) return 0xFFFFFFFFu;
    uint64_t t = (uint64_t)bytes * 1000u / bps + DFU_VALIDATE_MS + DFU_REBOOT_MS + DFU_COPY_MS;
    return t > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)t;
}
