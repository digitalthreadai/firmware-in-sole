#ifndef PINS_ASSUMED_H
#define PINS_ASSUMED_H
/* ASSUMED pins: no pin list exists yet in Kepler for the sole board.
 * Replace with the board's BOARD_* names when the board is built. */
#define PIN_SPI_SCK    20u
#define PIN_SPI_MOSI   17u
#define PIN_SPI_MISO   19u
#define PIN_CS_PCAP_A  14u
#define PIN_CS_PCAP_B  15u
#define PIN_CS_IMU     16u
#define PIN_CHG_STAT1  21u /* low = charging */
#define PIN_CHG_STAT2  22u /* low = done; both low = fault */
#define PIN_SHIP       23u /* high = charger ship mode */
#define PIN_SHIP_REQ   24u /* factory strap, low = request */
/* Cell sense on AIN0 (P0.02) through a 1:2 divider */
#endif
