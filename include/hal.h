#ifndef HAL_H
#define HAL_H
/* Thin hardware layer: the only boundary between portable logic and the nRF52840. */
#include <stdint.h>
#include <stddef.h>

typedef enum { HAL_CS_PCAP_A = 0, HAL_CS_PCAP_B = 1, HAL_CS_IMU = 2 } hal_cs_t;

void hal_init(void);
int hal_spi_xfer(hal_cs_t cs, const uint8_t *tx, uint8_t *rx, size_t len); /* len <= 32 */
uint32_t hal_millis(void);
uint16_t hal_cell_mv(void);
float hal_die_temp_c(void);
uint8_t hal_charger_status(void); /* bit0 charging, bit1 done, bit2 fault */
int hal_ship_request(void);        /* factory strap / end-of-line command */
int hal_flash_erase(uint32_t off);  /* 4 KB page in the data region */
int hal_flash_write(uint32_t off, const void *data, size_t len);
int hal_flash_read(uint32_t off, void *data, size_t len);
void hal_ship_mode(void);
void hal_sleep_until_event(void);
int hal_ble_notify(uint8_t chr, const uint8_t *buf, size_t len);
size_t hal_ble_poll_write(uint8_t *buf, size_t cap);

#endif
