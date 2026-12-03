#include "power.h"
#include <string.h>

charge_state_t power_charge_state(uint8_t b)
{
    if (b & 4u) return CHG_FAULT;
    if (b & 2u) return CHG_DONE;
    if (b & 1u) return CHG_CHARGING;
    return CHG_NONE;
}

/* Li-ion open-circuit voltage curve (typical, to be fitted to the cell) */
static const uint16_t OCV_MV[9] = {3000u, 3450u, 3600u, 3700u, 3750u, 3850u, 3950u, 4100u, 4200u};
static const uint8_t OCV_PCT[9] = {0u, 5u, 10u, 30u, 50u, 70u, 80u, 95u, 100u};

uint8_t power_soc_from_mv(uint16_t mv)
{
    if (mv <= OCV_MV[0]) return 0u;
    if (mv >= OCV_MV[8]) return 100u;
    for (int i = 1; i < 9; i++) {
        if (mv < OCV_MV[i]) {
            uint32_t span = (uint32_t)(OCV_MV[i] - OCV_MV[i - 1]);
            uint32_t in = (uint32_t)(mv - OCV_MV[i - 1]);
            return (uint8_t)(OCV_PCT[i - 1] + (uint32_t)(OCV_PCT[i] - OCV_PCT[i - 1]) * in / span);
        }
    }
    return 100u;
}

void batt_init(batt_mon_t *b)
{
    memset(b, 0, sizeof *b);
}

uint32_t batt_meas_period_ms(power_mode_t m)
{
    switch (m) {
    case MODE_SESSION: case MODE_DFU: return 10000u;
    case MODE_WEAR: case MODE_SYNC: return 30000u;
    default: return 0u;
    }
}

int batt_tick(batt_mon_t *b, power_mode_t m, uint32_t now, uint16_t mv)
{
    uint32_t p = batt_meas_period_ms(m);
    if (p == 0u) return 0;
    if (b->started && now - b->last_ms < p) return 0;
    b->started = 1; b->last_ms = now;
    uint8_t soc = power_soc_from_mv(mv);
    if (!b->low && soc < 10u) { b->low = 1; return 1; }
    if (b->low && soc >= 12u) b->low = 0;
    return 0;
}

/* Average currents in uA per mode (assumed typicals; confirm on the bench) */
float power_mode_current_ua(power_mode_t m)
{
    switch (m) {
    case MODE_WEAR:  /* MCU 60, 2 x PCAP04 @25 Hz 36, accel LP 30 Hz 10, sync bursts 12, charger+protection 3 */
        return 60.0f + 36.0f + 10.0f + 12.0f + 3.0f;
    case MODE_SESSION: /* MCU 450, 2 x PCAP04 @200 Hz 240, accel+gyro HP 480 Hz 650, BLE 10 Hz 350, misc 3 */
        return 450.0f + 240.0f + 650.0f + 350.0f + 3.0f;
    case MODE_SYNC: return 5000.0f;
    case MODE_DFU: return 6000.0f;
    default: return power_ship_current_ua();
    }
}

float power_daily_avg_mw(float wear_h, float session_h, float cell_v)
{
    float h = wear_h + session_h;
    if (h <= 0.0f) return 0.0f;
    float ua = (power_mode_current_ua(MODE_WEAR) * wear_h + power_mode_current_ua(MODE_SESSION) * session_h) / h;
    return ua * cell_v / 1000.0f;
}

/* Ship mode: charger battery FET off; residual = charger ship IQ 0.05 uA + protection IC 0.4 uA (assumed) */
float power_ship_current_ua(void)
{
    return 0.05f + 0.40f;
}

int power_ship_sequence(int s[8])
{
    s[0] = SHIP_STOP_PCAP; s[1] = SHIP_IMU_OFF; s[2] = SHIP_SAVE_STORE; s[3] = SHIP_RADIO_OFF; s[4] = SHIP_CHARGER_SHIP;
    return 5;
}
