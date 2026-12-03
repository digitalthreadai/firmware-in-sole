# Smart Sole firmware: design

Target: nRF52840 (Cortex-M4F), bare-metal scaffold. Sensors: 2 x PCAP04 capacitance read-out (4 zones + reference each), LSM6DSV32X IMU, both on SPIM0.

## Modules and the requirements they implement

| Module | Requirements |
|---|---|
| src/sense.c: sampling plan, IMU register set, PCAP04 timing + result parsing | REQ-00186, REQ-00189, REQ-00245, REQ-00246, REQ-00250, REQ-00251 |
| src/sense.c: per-zone calibration, temperature compensation, CRC-checked A/B calibration slots | REQ-00243 |
| src/gait.c: steps, cadence, contact time, foot strike, pressure and medial-lateral balance, stride + speed (ZUPT) | REQ-00191 to REQ-00196, REQ-00190 |
| src/gait.c: coaching events (rate-limited to one per type per 60 s) | REQ-00228 (feeds the app's tips) |
| src/power.c: state of charge, low-battery alert, charge state, current budget, ship sequence | REQ-00162, REQ-00213, REQ-00216 |
| src/store.c: per-minute metric ring, 2048 records (34 h) | REQ-00230 |
| src/link.c: encryption gate, pairing window, shared clock, A/B update with rollback | REQ-00233 to REQ-00237 |
| src/payload.c: INT-00001 payloads via the generated data_contract.h | all streamed metrics |

## Assumptions to confirm

- Pins: no pin list exists in Kepler yet; hal/target/pins_assumed.h holds assumed pins.
- LSM6DSV32X: session 480 Hz accel + gyro (closest ODR >= 400 Hz), +-32 g, +-2000 dps, FIFO watermark 12 sets (25 ms). Wear runs the accelerometer alone at 30 Hz low power: the LSM6DSV family has no 26 Hz rate, so the recorded 26 Hz decision becomes 30 Hz. Register values follow the datasheet and must be checked on hardware.
- PCAP04: 20 us per discharge, 32 averages, 5 ports per chip -> 3.5 ms cycle (both chips in parallel), result registers read as unsigned Q5.27; opcodes and result address to be confirmed against the datasheet.
- Sole temperature = nRF die temperature (pod-mounted).
- Forward acceleration = IMU X axis minus the gravity projection seen at foot-flat (crude; a full attitude filter is a follow-up).
- Currents per mode are assumed datasheet typicals (wear 121 uA, session 1.69 mA) giving 0.81 mW over the 16 h profile; to be measured.
- Ship mode opens the charger's battery FET; residual 0.45 uA (charger + protection IC, assumed).
- Low-battery alert: measured every 30 s in wear, 10 s in a session; the app is assumed to reconnect within 20 s of fast advertising.
- Firmware update uses A/B slots with a 30 s boot-confirm window and swap-back.
- The Bluetooth stack is NOT in this scaffold: hal_ble_notify / hal_ble_poll_write are stubs on target. Link encryption itself is done by the stack; the firmware only gates sending on an LESC link with a >= 128-bit key.

## Test data

All traces in test/ are SYNTHETIC (generated in the test files: trapezoidal pressure roll-over at 200 Hz, half-sine swing acceleration at 400 Hz with bias, deterministic noise). They prove the algorithms against their own references, not accuracy on real feet.
