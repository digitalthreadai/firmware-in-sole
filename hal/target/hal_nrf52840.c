/* Register-level nRF52840 implementation (nRF52840 Product Specification v1.x addresses) */
#include "hal.h"
#include "pins_assumed.h"
#include <string.h>

#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define CLOCK 0x40000000u
#define POWER 0x40000000u
#define SPIM0 0x40003000u
#define SAADC 0x40007000u
#define TEMP  0x4000C000u
#define RTC1  0x40011000u
#define NVMC  0x4001E000u
#define P0    0x50000000u
#define DATA_FLASH 0x000F8000u /* last 32 KB reserved for calibration + data */

static void gpio_out(uint32_t pin, int v) { REG(P0 + (v ? 0x508u : 0x50Cu)) = 1u << pin; }
static int gpio_in(uint32_t pin) { return (int)((REG(P0 + 0x510u) >> pin) & 1u); }

static uint32_t cs_pin(hal_cs_t c)
{
    return c == HAL_CS_PCAP_A ? PIN_CS_PCAP_A : (c == HAL_CS_PCAP_B ? PIN_CS_PCAP_B : PIN_CS_IMU);
}

void hal_init(void)
{
    REG(CLOCK + 0x518u) = 1u;          /* LFCLKSRC = crystal */
    REG(CLOCK + 0x104u) = 0u;
    REG(CLOCK + 0x008u) = 1u;          /* TASKS_LFCLKSTART */
    while (REG(CLOCK + 0x104u) == 0u) { }
    REG(RTC1 + 0x508u) = 0u;           /* PRESCALER: 32768 Hz */
    REG(RTC1 + 0x000u) = 1u;           /* TASKS_START */
    REG(P0 + 0x518u) = (1u << PIN_CS_PCAP_A) | (1u << PIN_CS_PCAP_B) | (1u << PIN_CS_IMU) |
                       (1u << PIN_SPI_SCK) | (1u << PIN_SPI_MOSI) | (1u << PIN_SHIP);
    gpio_out(PIN_CS_PCAP_A, 1); gpio_out(PIN_CS_PCAP_B, 1); gpio_out(PIN_CS_IMU, 1); gpio_out(PIN_SHIP, 0);
    REG(P0 + 0x700u + 4u * PIN_CHG_STAT1) = 3u << 2; /* input, pull-up */
    REG(P0 + 0x700u + 4u * PIN_CHG_STAT2) = 3u << 2;
    REG(P0 + 0x700u + 4u * PIN_SHIP_REQ) = 3u << 2;
    REG(SPIM0 + 0x508u) = PIN_SPI_SCK;
    REG(SPIM0 + 0x50Cu) = PIN_SPI_MOSI;
    REG(SPIM0 + 0x510u) = PIN_SPI_MISO;
    REG(SPIM0 + 0x524u) = 0x40000000u; /* 4 Mbps */
    REG(SPIM0 + 0x500u) = 7u;          /* ENABLE SPIM */
    REG(SAADC + 0x5F0u) = 2u;          /* 12-bit */
    REG(SAADC + 0x510u) = 1u;          /* CH[0].PSELP = AIN0 */
    REG(SAADC + 0x518u) = 0x00020000u; /* gain 1/6, internal 0.6 V, 10 us */
    REG(SAADC + 0x500u) = 1u;
}

int hal_spi_xfer(hal_cs_t cs, const uint8_t *tx, uint8_t *rx, size_t n)
{
    static uint8_t txb[32], rxb[32];
    if (n == 0u || n > sizeof txb) return -1;
    if (tx) memcpy(txb, tx, n); else memset(txb, 0, n);
    REG(SPIM0 + 0x554u) = (cs == HAL_CS_IMU) ? 0x6u : 0x2u; /* IMU mode 3, PCAP04 mode 1 */
    REG(SPIM0 + 0x544u) = (uint32_t)(uintptr_t)txb; REG(SPIM0 + 0x548u) = (uint32_t)n;
    REG(SPIM0 + 0x534u) = (uint32_t)(uintptr_t)rxb; REG(SPIM0 + 0x538u) = (uint32_t)n;
    gpio_out(cs_pin(cs), 0);
    REG(SPIM0 + 0x118u) = 0u;
    REG(SPIM0 + 0x010u) = 1u;
    while (REG(SPIM0 + 0x118u) == 0u) { }
    gpio_out(cs_pin(cs), 1);
    if (rx) memcpy(rx, rxb, n);
    return 0;
}

uint32_t hal_millis(void)
{
    static uint32_t last, hi;
    uint32_t c = REG(RTC1 + 0x504u) & 0xFFFFFFu;
    if (c < last) hi++;
    last = c;
    uint64_t ticks = ((uint64_t)hi << 24) | c;
    return (uint32_t)(ticks * 1000u / 32768u);
}

uint16_t hal_cell_mv(void)
{
    static volatile int16_t res;
    REG(SAADC + 0x62Cu) = (uint32_t)(uintptr_t)&res;
    REG(SAADC + 0x630u) = 1u;
    REG(SAADC + 0x104u) = 0u;
    REG(SAADC + 0x000u) = 1u;
    REG(SAADC + 0x004u) = 1u;
    while (REG(SAADC + 0x104u) == 0u) { }
    int32_t r = res < 0 ? 0 : res;
    return (uint16_t)((uint32_t)r * 3600u * 2u / 4096u);
}

float hal_die_temp_c(void)
{
    REG(TEMP + 0x100u) = 0u;
    REG(TEMP + 0x000u) = 1u;
    while (REG(TEMP + 0x100u) == 0u) { }
    int32_t t = (int32_t)REG(TEMP + 0x508u);
    REG(TEMP + 0x004u) = 1u;
    return (float)t * 0.25f; /* die temperature stands in for sole temperature (assumed) */
}

uint8_t hal_charger_status(void)
{
    int s1 = !gpio_in(PIN_CHG_STAT1), s2 = !gpio_in(PIN_CHG_STAT2);
    if (s1 && s2) return 4u;
    return (uint8_t)((s1 ? 1u : 0u) | (s2 ? 2u : 0u));
}

int hal_ship_request(void) { return !gpio_in(PIN_SHIP_REQ); }

static void nvmc_wait(void) { while (REG(NVMC + 0x400u) == 0u) { } }

int hal_flash_erase(uint32_t off)
{
    if (off >= 0x8000u) return -1;
    REG(NVMC + 0x504u) = 2u; nvmc_wait();
    REG(NVMC + 0x508u) = DATA_FLASH + off; nvmc_wait();
    REG(NVMC + 0x504u) = 0u; nvmc_wait();
    return 0;
}

int hal_flash_write(uint32_t off, const void *d, size_t n)
{
    if (off >= 0x8000u || n > 0x8000u - off || (off & 3u)) return -1;
    const uint8_t *s = (const uint8_t *)d;
    REG(NVMC + 0x504u) = 1u; nvmc_wait();
    for (size_t i = 0u; i < n; i += 4u) {
        uint32_t w = 0xFFFFFFFFu;
        size_t k = (n - i) < 4u ? (n - i) : 4u;
        memcpy(&w, s + i, k);
        REG(DATA_FLASH + off + i) = w; nvmc_wait();
    }
    REG(NVMC + 0x504u) = 0u; nvmc_wait();
    return 0;
}

int hal_flash_read(uint32_t off, void *d, size_t n)
{
    if (off >= 0x8000u || n > 0x8000u - off) return -1;
    memcpy(d, (const void *)(uintptr_t)(DATA_FLASH + off), n);
    return 0;
}

void hal_ship_mode(void)
{
    gpio_out(PIN_SHIP, 1);       /* charger opens the battery FET */
    REG(POWER + 0x500u) = 1u;    /* SYSTEMOFF, in case the FET is still closed */
    for (;;) { }
}

void hal_sleep_until_event(void) { __asm__ volatile ("wfe"); }

/* The Bluetooth stack (SoftDevice / controller) is not part of this bare-metal scaffold */
int hal_ble_notify(uint8_t c, const uint8_t *b, size_t n) { (void)c; (void)b; (void)n; return -1; }
size_t hal_ble_poll_write(uint8_t *b, size_t cap) { (void)b; (void)cap; return 0u; }
