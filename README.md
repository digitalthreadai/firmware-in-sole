# Smart Sole firmware (SW-00002)

Portable C logic for the Smart Sole pod: zone pressure with calibration, gait metrics, coaching events, battery and charging states, offline storage, shared clock and firmware-update rollback. Hardware access is behind include/hal.h (nRF52840 register-level in hal/target, fakes in hal/host).

CI proves: it compiles, the host unit tests pass (each named after its requirement) and the nRF52840 image cross-compiles. It has not run on hardware, and the Bluetooth stack is not included. See docs/DESIGN.md for assumptions.
