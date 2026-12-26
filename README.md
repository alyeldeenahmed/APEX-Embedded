# APEX Embedded

**V12 development has started:** [parameter collection and model foundation](V12_START_HERE.md), using the original V11 GPIO map. The V12 collector is read-only and has no actuator output path. It does not replace the V11 laptop controller or certify powered acceleration tracking. Motor constants, ESC mapping and corrected CG acceleration are still qualification inputs.

## Current project record

Start with the [project architecture, components, measurements and current wiring](docs/PROJECT_RECORD.md), [verification register](docs/PROJECT_VERIFICATION.md), and [remaining work](docs/PROJECT_REMAINING_WORK.md).

Current default laptop firmware is **original manual V11**: encoder SDA/SCL **10/11**, IMU SDA/SCL/INT **8/9/7**, ESC **4**, servo **5**. Its firmware files match the original archive byte for byte. The opposite-header (1/2, 39/40/21, 41/42) and R6 PCB variants have different pins; do not mix them. The Pi decoder wire format is unchanged.

[Full embedded technical report (PDF)](docs/reports/APEX_Embedded_Full_Technical_Report.pdf) · [Editable report](docs/reports/APEX_Embedded_Full_Technical_Report.md) · [Selected clean evidence](evidence/2026-12-24/README.md). Actual moving data are labelled by recorded profile; they are not attributed to V11. Fresh full-source C++ and ten-profile compile results are in [GitHub Actions](https://github.com/alyeldeenahmed/APEX-Embedded/actions).

[Passing full-source verification](https://github.com/alyeldeenahmed/APEX-Embedded/actions/runs/51642325900): 83 Python tests, six C++ suites, packet/receipt compatibility and all ten ESP builds. The [permanent result receipt](evidence/2026-12-24/github_ci_result.json) identifies the exact software revision. Physical vehicle qualification remains open.

The owner reports successful Pi reception. Sensor reliability is still open: the latest screenshot showed IMU bus faults and increasing encoder read errors. V11 has manual STOP behavior and is not an approved autonomous safety configuration. Other firmware profiles keep their own pins and policies.

Use [the receive-only Pi decoder](pi_decoder_test.py) and [frame specification](docs/ESP_TO_PI_TELEMETRY_V1.md). Older milestone text below describes earlier configurations and must not override this current record.

## Historical milestones and reference implementations

Latest review: [Control and Perception interface audit](docs/INTERFACE_AUDIT_2026_11_09.md).
Control requires measured wheel direction; unsigned driving is not approved.
Start individual hardware measurements with the [bench guide index](docs/bench/00_Start_Here.md).
These procedures contain no completed physical test results.

Integration update (9 November 2026): [Perception decisions, proposed wheel diagnostics v2, and remaining hardware gates](docs/PERCEPTION_DECISIONS_2026_11_09.md). Default wire profile remains v1 at 100 Hz; v2 requires explicit opt-in and peer acceptance.

Embedded firmware and interface development for the APEX TT-02 graduation project.

**Current milestone:** integrated embedded software implementation, pending physical
validation and joint interface approval. `--vehicle` includes IMU acquisition,
motor-mounted MT6701 I2C acquisition, independent telemetry, Control request parsing, session/epoch
handling, replay/expiry enforcement, cancellation, status, acceleration-to-effort
mapping, steering/ESC PWM adapters and task watchdog. Outputs remain disabled and
calibration unset. The original three bench modes remain available.

- [Proposed command wire contract and lifecycle](docs/CONTROL_PROTOCOL.md)
- [Configuration inventory and hardware test plan](docs/INTEGRATED_TEST_PLAN.md)
- `control_link.py`: mixed-stream decoder and explicit one-shot bench client.
- `python tools/build_firmware.py --vehicle`: compile integrated N16R8 firmware.

No physical readings, motor response, timing guarantees or safe-stopping claims
are established by software tests. The current motor-mounted MT6701 supplies signed angle changes. Encoder continuity and installation checks still gate estimator and actuator use.

[Milestone 4 passing builds, tests and bench binary artifact](https://github.com/alyeldeenahmed/APEX-Embedded/actions/runs/41684429013)

[Milestone 3 passing build and tests](https://github.com/alyeldeenahmed/APEX-Embedded/actions/runs/41682300906)

[Milestone 2 passing build and tests](https://github.com/alyeldeenahmed/APEX-Embedded/actions/runs/41523561273)

## Software and design before hardware

- [Active checklist and completion criteria](docs/PRE_HARDWARE_CHECKLIST.md)
- [Offline replay and validation](docs/OFFLINE_HANDOVER.md)
- [Electrical and mechanical release requirements](docs/DESIGN_RELEASE.md)
- Run `python tools/validate_software.py --firmware` for explicit test/build evidence.

## Team handover

- [State contract v0.4 review, timing extension and ownership](docs/STATE_V04_REVIEW.md)
- Integrated telemetry includes paired independent 64-bit sensor timestamps;
  `sensor_events.py` supplies raw, deduplicated events for the Pi bridge.
- Optional planned-rate build: `python tools/build_firmware.py --vehicle --telemetry-hz 200`.
  Default remains 100 Hz; wheel acquisition is 100 Hz. Neither rate is physically validated.

- [Progress and next milestones](docs/PROGRESS.md)
- [Planned hardware baseline](docs/HARDWARE.md)
- [Interface decisions and open questions](docs/INTERFACES.md)
- [Validation results](docs/VALIDATION.md)
- [Build settings and packet compatibility checks](docs/BUILD.md)
- [MPU-6050 acquisition prototype and remaining limitations](docs/IMU.md)
- [Standalone IMU wiring and test procedure](docs/IMU_BENCH.md)
- [Change history](CHANGELOG.md)

Related team repositories:

- Control: https://github.com/Maxrwan/MPC_Controller_v1_IronManStyle
- Perception: https://github.com/FatmaAshraf23/grad-perception

The linked teams' software and documents are external references. This repository
does not claim their interfaces have been jointly approved or physically integrated.

## Historical milestone 1: telemetry packet

Status: software prototype. No hardware tests or actuator outputs. The default mode
uses simulated values; the optional IMU mode is documented in docs/IMU.md.

This milestone implements the 54-byte data frame in the Perception v0.1 agreement.
The ESP32 sketch sends simulated values for bench development only. All sensor-valid
bits are deliberately zero, so a real estimator must not treat the data as valid.
Do not connect this prototype to the vehicle's autonomous operating pipeline.

## Files

- `firmware/telemetry_demo/telemetry_demo.ino`: Arduino ESP32-S3 bench sketch.
- `firmware/telemetry_demo/packet.h`: explicit byte serialization and CRC.
- `protocol.py`: computer-side encoder, stream decoder and simulated capture.
- `test_protocol.py`: independent CRC reference and packet/parser tests.

## Computer-only use

Run from this directory with Python 3 (no extra packages):

```
python -m unittest -v
python protocol.py generate demo.bin
python protocol.py decode demo.bin
```

The generated capture represents one second of sample timestamps; generation itself
is not paced in real time and does not establish hardware timing performance.

## ESP32 bench use (later)

Install Arduino IDE and Espressif's ESP32 board support. Open the `telemetry_demo`
sketch, select the exact ESP32-S3 board and its N16R8 memory settings, then build/upload.
The sketch uses `Serial` at 921600 baud and schedules data at 100 Hz and sync at 1 Hz.
The USB/UART route depends on the board configuration and must be verified before use.
The reproducible build profile now selects UART0 via a USB-to-UART bridge; see
`firmware/build-config.json`. Native USB is not enabled by that profile.
There is no debug text on the data port. Loop scheduling is a prototype, not a verified
real-time guarantee; delayed releases are skipped rather than sent as a catch-up burst.

## Data frame (54 bytes, little-endian)

| Offset | Bytes | Field |
|---|---|---|
| 0 | 2 | Sync A5 5A |
| 2 | 1 | Type 01 |
| 3 | 1 | Version 01 |
| 4 | 1 | Flags |
| 5 | 1 | Reserved, zero |
| 6 | 2 | Sequence, unsigned, wraps modulo 65536 |
| 8 | 4 | IMU sample time in microseconds, low 32 bits |
| 12 | 12 | Gyro x/y/z, float32 rad/s, no bias removal |
| 24 | 12 | Acceleration x/y/z, float32 m/s², includes gravity |
| 36 | 4 | Cumulative signed encoder ticks |
| 40 | 4 | Wheel speed float32 m/s |
| 44 | 2 | Wheel sample age, microseconds |
| 46 | 4 | Road-wheel angle float32 radians, positive left |
| 50 | 2 | Steering sample age, microseconds |
| 52 | 2 | CRC-16/CCITT-FALSE over bytes 2–51 |

CRC parameters: polynomial 0x1021, initial 0xFFFF, no reflection, xor-out zero.
Flags: bit 0 IMU valid, 1 wheel valid, 2 steering valid, 3 calibrating,
4 standstill, 5 steering measured, 6 reset seen; bit 7 reserved.

## Explicit provisional choices

- The 14-byte sync frame uses CRC over bytes 2–11 (type, version, uint64 timestamp),
  confirmed by Perception in its Rev 2 reply.
  Confirm this with Perception before freezing the interface.
- Sync timestamps use the same boot-relative microsecond clock as data timestamps.
- The simulated first packet has reset_seen set. Validity flags remain false.
- The decoder checks framing/CRC and displays values; it is not Perception's ROS
  bridge, clock mapping, freshness monitor or EKF.
- Real sample timestamps must come from sensor acquisition. The sketch's timestamps
  represent synthetic sample generation only.

## Remaining physical and cross-team work

Run on the selected board; measure timing, sensor behavior and all calibration
parameters; confirm the remaining wheel-v2/command semantics with the teams;
integrate the Pi-owned ROS bridge and Safety supervisor. Actuator adapter software
exists in integrated mode, but outputs cannot be enabled with default calibration.
