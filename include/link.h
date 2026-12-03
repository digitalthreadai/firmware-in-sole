#ifndef LINK_H
#define LINK_H
#include <stdint.h>

/* REQ-00235: data is sent only on an LE Secure Connections link with a key of at least 128 bits */
int link_may_send(int encrypted, int key_bytes, int lesc);

/* REQ-00233: pairing window and budget (assumed discovery and handshake times) */
#define LINK_PAIR_WINDOW_MS 60000u
#define LINK_DISCOVERY_MS 3000u
#define LINK_PAIR_HANDSHAKE_MS 4000u
typedef struct { int open; uint32_t t0; } pair_t;
void pair_open(pair_t *p, uint32_t now);
void pair_tick(pair_t *p, uint32_t now);
uint32_t pair_adv_interval_ms(const pair_t *p);
uint32_t link_pairing_budget_ms(uint32_t soles);

/* REQ-00234: shared session clock with drift-rate correction */
typedef struct { double l0, r0, ll, lr, rate; uint32_t n; } sync_clock_t;
void clk_init(sync_clock_t *c);
void clk_set(sync_clock_t *c, double local_ms, double ref_ms);
double clk_now(const sync_clock_t *c, double local_ms);

/* REQ-00236 / REQ-00237: A/B firmware update with rollback */
typedef enum { DFU_IDLE = 0, DFU_RECEIVING, DFU_PENDING_BOOT, DFU_CONFIRMED, DFU_REVERTED } dfu_state_t;
typedef struct {
    dfu_state_t st;
    uint32_t size, got, crc_expect, crc, last_rx_ms, boot_ms, restored_ms;
    uint8_t active_bank;
} dfu_t;
#define DFU_IDLE_TIMEOUT_MS 20000u
#define DFU_BOOT_CONFIRM_MS 30000u
#define DFU_REBOOT_MS 2000u
#define DFU_COPY_MS 15000u
#define DFU_VALIDATE_MS 2000u
void dfu_start(dfu_t *d, uint32_t size, uint32_t crc, uint32_t now);
void dfu_chunk(dfu_t *d, const uint8_t *b, uint32_t n, uint32_t now);
void dfu_finish(dfu_t *d, uint32_t now);
void dfu_tick(dfu_t *d, uint32_t now);
void dfu_boot_confirm(dfu_t *d);
uint32_t dfu_install_time_ms(uint32_t image_bytes, uint32_t bytes_per_s);

#endif
