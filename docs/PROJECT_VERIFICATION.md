# Project verification register

This register supersedes blanket statements that all software/hardware tests
are complete. Preserve raw files and test conditions for each physical result.

| Item | Evidence currently available | Status / required next evidence |
|---|---|---|
| Python host regression | 83 tests passed in this update session | PASS for current local tree; CI is separate |
| Original V11 ESP compile | ESP32 core 3.3.0; 386755 flash bytes; 24404 static RAM bytes | PASS, compile only |
| Other ESP profiles | All ten builds PASS in Actions run 51642325900, software revision 1ff01316b26481da3f7b7d76eafbbdb40bd192db | Permanent receipt in dated evidence; subsequent publication is checked independently |
| C++ model/protocol tests | Six suites plus cross-language packets and Pi receipt round-trip PASS in the same run | Fresh CI evidence, not inferred from Python results |
| Offline Pi decoder fixture | Simulated fixture, one matched pair, CRC/header errors 0 | PASS for fixture; not physical data |
| Actual Pi reception | Owner reports test complete and messages readable | Reported success; attach JSONL, summary, Pi OS and firmware/pin revision |
| IMU stationary readings | Two selected clean pre-recovery CSV subsets and recomputed raw SI statistics in dated evidence | Data acquired; whole-run and final-installation reliability remain open |
| IMU configuration | +/-4 g, +/-1000 deg/s, DLPF 3 in source | Implemented; confirm runtime register checks and axes after assembly |
| IMU installed axes | Earlier direction test accepted provisionally; axes-confirmed remains false | Confirm actual final orientation and mapping |
| Encoder read/rotation | ACK/count and running speed observations earlier | Latest screenshot has increasing I2C errors; unresolved |
| Steering static mapping | 1250/1500/1750 us and both front-wheel angles supplied by owner | Recorded; dynamic delay/rate not measured |
| ESC neutral/forward start | Owner observations: neutral 1500 us; repeatable start around 1565 us on stands | Bench observation; repeat under actual load |
| Acceleration/braking controller | Code, synthetic tests, bench logs and controller revisions | Ground tracking, slip effects and model identification pending |
| Motor suppression / wiring | Manufacturer information and wiring proposals | Actual components/placement not fully confirmed |
| Pi power supply and protection | Generic step-down and fuse intention | Exact model, connector and load/transient qualification pending |

## Sensor fault interpretation

V11 IMU states: Retry=0, ResetWait=1, WakeWait=2, Configure=3, Ready=4.
Faults: None=0, Bus=1, Identity=2, Configuration=3, NoData=4.
Repeated Ready -> Retry transitions with Bus=1 indicate failed communication.
An axes-confirmation gate does not cause I2C transaction errors.

An unplugged ESC/servo does not invalidate a sensor-only disarmed test. Encoder
NA plus increasing read-error counters is not evidence of a healthy stationary
zero. Stop interpreting controller output as validated while feedback is missing.

## Capture requirements

For every new physical run record firmware/profile and pin-map revision, power
source, mounted components, commanded inputs, load/raised-wheel condition, raw
JSONL/CSV, summary, duration and anomalies. Keep simulated fixtures separately
labelled. Do not replace a failed interval with an invented valid value.

Do not publish local absolute paths, access tokens or personal captures by
accident. Add selected sanitized measurement files intentionally with an index.
