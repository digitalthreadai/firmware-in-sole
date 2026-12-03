/* Smart Sole main loop. Pins are ASSUMED (hal/target/pins_assumed.h): no pin list exists yet. */
#include <string.h>
#include "hal.h"
#include "sense.h"
#include "gait.h"
#include "power.h"
#include "store.h"
#include "link.h"
#include "payload.h"

enum { CHR_LIVE = 0, CHR_STEP = 1, CHR_STATE = 2, CHR_COACH = 3, CHR_BATT = 4 };
enum { CMD_STOP = 0, CMD_START = 1, CMD_SYNC = 2, CMD_SET_CLOCK = 3 };
#define PCAP_OP_POR 0x88u
#define PCAP_OP_CDC_START 0x8Cu
#define PCAP_OP_RD_RESULT 0x40u
#define PCAP_RES_ADDR 0x03u
#define CAL_SLOT 4096u

static zone_cal_t cal[8];
static gait_t gait;
static coach_t coach;
static batt_mon_t batt;
static store_t store;
static sync_clock_t clk;
static power_mode_t mode = MODE_WEAR;
static const uint8_t SIDE = 0u; /* written per sole at production; left assumed here */
static uint8_t buf[PAYLOAD_BUF];
static uint32_t minute_cur, n_step;
static float cad_sum, ct_sum, spd_sum;

static void load_cal(void)
{
    uint8_t b[CAL_BYTES];
    zone_cal_t c[8];
    uint32_t seq = 0u, best = 0u;
    int ok = 0;
    for (uint32_t s = 0u; s < 2u; s++) {
        if (hal_flash_read(s * CAL_SLOT, b, sizeof b) == 0 && cal_deserialize(b, sizeof b, c, &seq) == 0 && (!ok || seq > best)) {
            memcpy(cal, c, sizeof c); best = seq; ok = 1;
        }
    }
    if (!ok) for (int z = 0; z < 8; z++) { cal[z].r0 = 1.0f; cal[z].gain = 2000.0f; cal[z].quad = 0.0f; cal[z].tc_r0 = 0.0f; cal[z].tc_gain = 0.0f; }
}

static void apply_imu(void)
{
    reg_write_t w[8];
    size_t n = imu_config(mode, w, 8u);
    for (size_t i = 0u; i < n; i++) { uint8_t tx[2] = {w[i].reg, w[i].val}; (void)hal_spi_xfer(HAL_CS_IMU, tx, NULL, 2u); }
}

static void read_pressure(float kpa[8])
{
    float t = hal_die_temp_c();
    for (uint32_t chip = 0u; chip < 2u; chip++) {
        hal_cs_t cs = chip ? HAL_CS_PCAP_B : HAL_CS_PCAP_A;
        uint8_t tx[17] = {0}, rx[17];
        float r[4] = {0};
        tx[0] = (uint8_t)(PCAP_OP_RD_RESULT | PCAP_RES_ADDR);
        (void)hal_spi_xfer(cs, tx, rx, 17u);
        if (pcap_parse_ratios(rx + 1, 16u, r) != 0) memset(r, 0, sizeof r);
        for (uint32_t i = 0u; i < 4u; i++) kpa[chip * 4u + i] = zone_pressure_kpa(&cal[chip * 4u + i], r[i], t);
        tx[0] = PCAP_OP_CDC_START;
        (void)hal_spi_xfer(cs, tx, NULL, 1u);
    }
}

static void read_imu(float a[3], float g[3])
{
    uint8_t tx[13] = {0}, rx[13];
    tx[0] = 0x80u | 0x22u; /* OUTX_L_G .. OUTZ_H_A */
    (void)hal_spi_xfer(HAL_CS_IMU, tx, rx, 13u);
    for (int i = 0; i < 3; i++) {
        int16_t gr = (int16_t)((uint16_t)rx[1 + 2 * i] | ((uint16_t)rx[2 + 2 * i] << 8));
        int16_t ar = (int16_t)((uint16_t)rx[7 + 2 * i] | ((uint16_t)rx[8 + 2 * i] << 8));
        g[i] = (float)gr * 0.070f;
        a[i] = (float)ar * 0.000976f;
    }
}

static uint32_t session_ms(uint32_t now)
{
    double t = clk_now(&clk, (double)now);
    return t <= 0.0 ? 0u : (uint32_t)((uint64_t)t & 0xFFFFFFFFu);
}

static void notify_state(void)
{
    payload_state(buf, (uint8_t)power_charge_state(hal_charger_status()), (uint8_t)mode, hal_cell_mv(), (uint8_t)batt.low, store_hours_x10(&store));
    (void)hal_ble_notify(CHR_STATE, buf, sizeof buf);
}

static void flush_minute(void)
{
    store_rec_t r;
    memset(&r, 0, sizeof r);
    if (n_step == 0u) return;
    r.minute = minute_cur;
    r.steps = (uint16_t)(n_step > 65535u ? 65535u : n_step);
    r.cadence_x10 = (uint16_t)(cad_sum / (float)n_step * 10.0f);
    r.contact_ms = (uint16_t)(ct_sum / (float)n_step);
    r.speed_cms = (uint16_t)(spd_sum / (float)n_step * 100.0f);
    store_push(&store, &r);
    n_step = 0u; cad_sum = ct_sum = spd_sum = 0.0f;
}

static void log_step(uint32_t now, const gait_step_t *s)
{
    uint32_t m = session_ms(now) / 60000u;
    if (n_step && m != minute_cur) flush_minute();
    minute_cur = m; n_step++;
    cad_sum += s->cadence_spm; ct_sum += s->contact_ms; spd_sum += s->speed_mps;
}

static void set_mode(power_mode_t m) { mode = m; apply_imu(); notify_state(); }

static void enter_ship(void)
{
    int st[8];
    int n = power_ship_sequence(st);
    for (int i = 0; i < n; i++) {
        if (st[i] == SHIP_STOP_PCAP) { uint8_t op = PCAP_OP_POR; (void)hal_spi_xfer(HAL_CS_PCAP_A, &op, NULL, 1u); (void)hal_spi_xfer(HAL_CS_PCAP_B, &op, NULL, 1u); }
        else if (st[i] == SHIP_IMU_OFF) { mode = MODE_SHIP; apply_imu(); }
        else if (st[i] == SHIP_SAVE_STORE) flush_minute();
        else if (st[i] == SHIP_CHARGER_SHIP) hal_ship_mode();
    }
}

static void handle_cmd(uint32_t now)
{
    uint8_t in[16];
    if (hal_ble_poll_write(in, sizeof in) < 5u) return;
    uint8_t cmd; uint32_t tv;
    payload_command(in, &cmd, &tv);
    if (cmd == CMD_START) set_mode(MODE_SESSION);
    else if (cmd == CMD_STOP) { flush_minute(); set_mode(MODE_WEAR); }
    else if (cmd == CMD_SET_CLOCK) clk_set(&clk, (double)now, (double)tv);
    else if (cmd == CMD_SYNC) { store_rec_t r; while (store_pop(&store, &r)) { /* sent by the radio layer */ } notify_state(); }
}

int main(void)
{
    hal_init();
    load_cal();
    gait_init(&gait); coach_init(&coach); batt_init(&batt); store_init(&store); clk_init(&clk);
    apply_imu();
    uint32_t next_p = 0u, next_i = 0u, next_live = 0u;
    uint16_t seq = 0u;
    float g0 = 0.0f, a[3] = {0}, g[3] = {0};
    for (;;) {
        uint32_t now = hal_millis();
        sample_plan_t p = sense_plan(mode);
        if (hal_ship_request()) enter_ship();
        if (p.imu_odr_hz && (int32_t)(now - next_i) >= 0) {
            next_i = now + (1000u / p.imu_odr_hz ? 1000u / p.imu_odr_hz : 1u);
            read_imu(a, g);
            if (gait.in_contact) g0 = 0.95f * g0 + 0.05f * a[0]; /* gravity projection at foot-flat */
            gait_imu_sample(&gait, (a[0] - g0) * 9.80665f, 1.0f / (float)p.imu_odr_hz);
        }
        if (p.pressure_hz && (int32_t)(now - next_p) >= 0) {
            float kpa[8];
            gait_step_t s;
            coach_event_t e;
            next_p = now + 1000u / p.pressure_hz;
            read_pressure(kpa);
            if (gait_pressure_sample(&gait, now, kpa, &s)) {
                payload_step(buf, SIDE, &s); (void)hal_ble_notify(CHR_STEP, buf, sizeof buf);
                log_step(now, &s);
                if (coach_step(&coach, now, &s, &e)) { payload_coach(buf, session_ms(now), SIDE, &e); (void)hal_ble_notify(CHR_COACH, buf, sizeof buf); }
            }
            if (mode == MODE_SESSION && (int32_t)(now - next_live) >= 0) {
                next_live = now + 100u;
                payload_live(buf, seq++, session_ms(now), SIDE, kpa, a, g); (void)hal_ble_notify(CHR_LIVE, buf, sizeof buf);
            }
        }
        if (batt_tick(&batt, mode, now, hal_cell_mv())) {
            notify_state();
            payload_battery(buf, power_soc_from_mv(hal_cell_mv())); (void)hal_ble_notify(CHR_BATT, buf, sizeof buf);
        }
        handle_cmd(now);
        hal_sleep_until_event();
    }
}
