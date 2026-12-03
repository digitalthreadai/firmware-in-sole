# Provenance

This firmware for SW-00002 Smart Sole Firmware was written by the Kepler copilot from the item's
requirements and the board's pin assignments, and committed after an engineer approved it.

Smart Sole firmware for the nRF52840: samples the eight capacitive zones through two PCAP04 read-out chips (200 Hz in a session, 25 Hz in wear) and the LSM6DSV32X (480 Hz accel + gyro in a session, accel-only low power in wear), applies per-zone calibration with temperature compensation stored in two CRC-checked flash slots, and computes steps, cadence, ground contact time, foot strike, heel/midfoot/forefoot pressure balance, medial-lateral balance, stride length and speed (ZUPT with drift correction) plus coaching events on the sole. Payloads for the INT-00001 Bluetooth service are built from the generated contract header; battery state of charge, low-battery alert, charge state, ship mode, 24 h offline metric storage, shared L/R clock, pairing window, link-encryption gate and an A/B firmware-update state machine with rollback are portable logic. Everything except the register-level HAL is host unit-tested against synthetic traces; the radio stack itself is not in this bare-metal scaffold and needs the vendor SDK and hardware.

## What CI proves

- The portable logic compiles and its unit tests pass on the CI runner (GitHub Actions, ubuntu-24.04),
  with AddressSanitizer and UndefinedBehaviorSanitizer on.
- The target image cross-compiles for nRF52840 (Cortex-M4F) with the GNU Arm Embedded toolchain.

It has NOT been run on real hardware. The hardware layer (hal/target) is compiled, not tested.

## What is real and what is not

- **Real, host-tested:** the product logic in src/ (advertising interval policy, alert patterns, button presses, battery thresholds and low-battery behaviour, power states, the battery-life budget) is compiled and unit-tested on the CI runner with sanitizers. It is the same code the target image runs.
- **Cross-compiled, no radio:** the target image is built for nRF52840 (Cortex-M4F) with a register-level HAL and NO Bluetooth stack (no SoftDevice, no Zephyr controller): it cannot advertise or connect. Radio behaviour needs the vendor SDK (choose the Zephyr scaffold for an open-source stack) and the hardware.

## Data contract

include/data_contract.h is generated from INT-00001 Smart Sole BLE Data Contract (sole ↔ phone app) ("Smart Sole BLE Data Contract" v1, digest 0b1284423ec50ba0); the companion app's codec is generated from the same contract.

## Requirements

- REQ-00162 Ship-mode current (tests carry REQ-00162)
- REQ-00186 Pressure sampling rate (tests carry REQ-00186)
- REQ-00189 Motion sampling rate (tests carry REQ-00189)
- REQ-00190 Pressure zone layout (tests carry REQ-00190)
- REQ-00191 Step count accuracy (tests carry REQ-00191)
- REQ-00192 Cadence accuracy (tests carry REQ-00192)
- REQ-00193 Contact time accuracy (tests carry REQ-00193)
- REQ-00194 Foot strike classification (tests carry REQ-00194)
- REQ-00195 Running speed accuracy (tests carry REQ-00195)
- REQ-00196 Stride length accuracy (tests carry REQ-00196)
- REQ-00213 Average power budget (tests carry REQ-00213)
- REQ-00216 Low-battery alert (tests carry REQ-00216)
- REQ-00228 Form coaching tip (tests carry REQ-00228)
- REQ-00230 Offline session storage (tests carry REQ-00230)
- REQ-00233 Pairing time (tests carry REQ-00233)
- REQ-00234 Left-right time alignment (tests carry REQ-00234)
- REQ-00235 Link encryption (tests carry REQ-00235)
- REQ-00236 Wireless firmware update (tests carry REQ-00236)
- REQ-00237 Failed update recovery (tests carry REQ-00237)
- REQ-00243 Temperature compensation (tests carry REQ-00243)
- REQ-00245 Readout aggregate conversion rate (tests carry REQ-00245)
- REQ-00246 Readout conversion cycle time (tests carry REQ-00246)
- REQ-00250 IMU output data rate (tests carry REQ-00250)
- REQ-00251 IMU sample buffer depth (tests carry REQ-00251)

## Pin assignments

- none found; the firmware assumes its pins
