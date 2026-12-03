#include "kt_test.h"
#include "power.h"

KT_TEST(test_REQ_00162_ship_mode_current)
{
    int st[8];
    int n = power_ship_sequence(st);
    KT_ASSERT(power_ship_current_ua() <= 1.0f);
    KT_ASSERT(n >= 2);
    KT_ASSERT_EQ(st[n - 1], SHIP_CHARGER_SHIP); /* battery FET opens last */
    KT_ASSERT_EQ(st[0], SHIP_STOP_PCAP);
    KT_ASSERT_EQ(sense_plan(MODE_SHIP).pressure_hz, 0u);
    KT_ASSERT_EQ(sense_plan(MODE_SHIP).imu_odr_hz, 0u);
    KT_ASSERT_EQ(batt_meas_period_ms(MODE_SHIP), 0u);
}

KT_TEST(test_REQ_00213_daily_average_power)
{
    /* 16 h profile: 15 h ordinary wear + 1 h running session, 3.7 V nominal cell */
    float mw = power_daily_avg_mw(15.0f, 1.0f, 3.7f);
    KT_ASSERT(mw > 0.0f);
    KT_ASSERT(mw <= 4.0f);
}

KT_TEST(test_REQ_00216_low_battery_alert_within_60s)
{
    const power_mode_t modes[2] = {MODE_WEAR, MODE_SESSION};
    for (int m = 0; m < 2; m++) {
        batt_mon_t b; uint32_t cross = 0u, alert = 0u;
        batt_init(&b);
        for (uint32_t t = 0u; t < 4000000u; t += 100u) {
            uint16_t mv = (uint16_t)(3800u - t / 10000u); /* falls 1 mV per 10 s */
            if (cross == 0u && power_soc_from_mv(mv) < 10u) cross = t;
            if (batt_tick(&b, modes[m], t, mv)) { alert = t; break; }
        }
        KT_ASSERT(cross > 0u && alert >= cross);
        KT_ASSERT(alert - cross + POWER_RECONNECT_BUDGET_MS <= 60000u);
    }
    KT_ASSERT_EQ(power_charge_state(1u), CHG_CHARGING);
    KT_ASSERT_EQ(power_charge_state(2u), CHG_DONE);
    KT_ASSERT_EQ(power_charge_state(4u), CHG_FAULT);
}
