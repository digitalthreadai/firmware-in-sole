/* Host fake of the hardware layer for unit tests */
#include "hal.h"
#include <string.h>

static uint32_t now_ms;
static uint8_t flash[8192];
static int shipped;

void hal_host_set_ms(uint32_t t) { now_ms = t; }
int hal_host_shipped(void) { return shipped; }

void hal_init(void) { memset(flash, 0xFF, sizeof flash); shipped = 0; }

int hal_spi_xfer(hal_cs_t cs, const uint8_t *tx, uint8_t *rx, size_t n)
{
    (void)cs; (void)tx;
    if (rx) memset(rx, 0, n);
    return 0;
}

uint32_t hal_millis(void) { return now_ms; }
uint16_t hal_cell_mv(void) { return 3900u; }
float hal_die_temp_c(void) { return 30.0f; }
uint8_t hal_charger_status(void) { return 0u; }
int hal_ship_request(void) { return 0; }

int hal_flash_erase(uint32_t off)
{
    if (off > sizeof flash - 4096u) return -1;
    memset(flash + off, 0xFF, 4096u);
    return 0;
}

int hal_flash_write(uint32_t off, const void *d, size_t n)
{
    if (off > sizeof flash || n > sizeof flash - off) return -1;
    memcpy(flash + off, d, n);
    return 0;
}

int hal_flash_read(uint32_t off, void *d, size_t n)
{
    if (off > sizeof flash || n > sizeof flash - off) return -1;
    memcpy(d, flash + off, n);
    return 0;
}

void hal_ship_mode(void) { shipped = 1; }
void hal_sleep_until_event(void) { now_ms += 1u; }
int hal_ble_notify(uint8_t c, const uint8_t *b, size_t n) { (void)c; (void)b; (void)n; return 0; }
size_t hal_ble_poll_write(uint8_t *b, size_t cap) { (void)b; (void)cap; return 0u; }
