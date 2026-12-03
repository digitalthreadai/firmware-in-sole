#ifndef SENSE_H
#define SENSE_H
#include <stdint.h>
#include <stddef.h>

typedef enum { MODE_SHIP = 0, MODE_WEAR = 1, MODE_SESSION = 2, MODE_SYNC = 3, MODE_DFU = 4 } power_mode_t;

/* REQ-00186, REQ-00189, REQ-00250, REQ-00251: sampling plan per power mode */
typedef struct {
    uint32_t pressure_hz;
    uint32_t imu_odr_hz;
    int gyro_on;
    uint32_t imu_fifo_watermark_sets;
} sample_plan_t;
sample_plan_t sense_plan(power_mode_t m);

/* LSM6DSV32X configuration as register writes (verify against the datasheet on hardware) */
typedef struct { uint8_t reg; uint8_t val; } reg_write_t;
#define IMU_FIFO_HW_WORDS 512u
size_t imu_config(power_mode_t m, reg_write_t *out, size_t cap);
uint32_t imu_odr_hz_from_code(uint8_t code);

/* PCAP04 conversion timing model, REQ-00245 / REQ-00246 */
typedef struct {
    uint32_t cycle_ns_per_port;
    uint32_t averages;
    uint32_t ports_per_chip; /* 4 zones + 1 reference */
    uint32_t overhead_us;
} pcap_cfg_t;
extern const pcap_cfg_t PCAP_CFG;
uint32_t pcap_cycle_us(const pcap_cfg_t *c);
uint32_t pcap_aggregate_conv_per_s(uint32_t trigger_hz, uint32_t zones);
int pcap_parse_ratios(const uint8_t *rx, size_t len, float ratio[4]);

/* Per-zone calibration with temperature compensation, REQ-00243 */
typedef struct { float r0, gain, quad, tc_r0, tc_gain; } zone_cal_t;
float zone_pressure_kpa(const zone_cal_t *c, float ratio, float temp_c);
#define CAL_BYTES 174u
size_t cal_serialize(const zone_cal_t cal[8], uint32_t seq, uint8_t *buf, size_t cap);
int cal_deserialize(const uint8_t *buf, size_t len, zone_cal_t cal[8], uint32_t *seq);
uint32_t crc32_upd(uint32_t crc, const uint8_t *d, size_t n);
uint32_t crc32_calc(const uint8_t *d, size_t n);

#endif
