#ifndef POWER_H
#define POWER_H
#include <stdint.h>
#include "sense.h"

typedef enum { CHG_NONE = 0, CHG_CHARGING = 1, CHG_DONE = 2, CHG_FAULT = 3 } charge_state_t;
charge_state_t power_charge_state(uint8_t status_bits);
uint8_t power_soc_from_mv(uint16_t mv);

/* REQ-00216: low-battery monitor */
#define POWER_RECONNECT_BUDGET_MS 20000u /* assumed: app auto-reconnects to fast advertising */
typedef struct { int low; int started; uint32_t last_ms; } batt_mon_t;
void batt_init(batt_mon_t *b);
uint32_t batt_meas_period_ms(power_mode_t m);
int batt_tick(batt_mon_t *b, power_mode_t m, uint32_t now_ms, uint16_t mv); /* 1 = send alert now */

/* REQ-00213 / REQ-00162: current budget (assumed datasheet typicals) */
float power_mode_current_ua(power_mode_t m);
float power_daily_avg_mw(float wear_h, float session_h, float cell_v);
float power_ship_current_ua(void);
enum { SHIP_STOP_PCAP = 1, SHIP_IMU_OFF = 2, SHIP_SAVE_STORE = 3, SHIP_RADIO_OFF = 4, SHIP_CHARGER_SHIP = 5 };
int power_ship_sequence(int steps[8]);

#endif
