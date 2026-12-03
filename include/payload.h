#ifndef PAYLOAD_H
#define PAYLOAD_H
#include <stdint.h>
#include <stddef.h>
#include "gait.h"

/* INT-00001 payloads, built only through the generated data_contract.h */
#define PAYLOAD_BUF 64u
void payload_live(uint8_t *buf, uint16_t seq, uint32_t t_ms, uint8_t side, const float kpa[8], const float acc_g[3], const float gyr_dps[3]);
void payload_step(uint8_t *buf, uint8_t side, const gait_step_t *s);
void payload_state(uint8_t *buf, uint8_t charge, uint8_t mode, uint16_t mv, uint8_t low, uint16_t hours_x10);
void payload_coach(uint8_t *buf, uint32_t t_ms, uint8_t side, const coach_event_t *e);
void payload_battery(uint8_t *buf, uint8_t soc);
void payload_command(const uint8_t *buf, uint8_t *cmd, uint32_t *t_ms);

#endif
