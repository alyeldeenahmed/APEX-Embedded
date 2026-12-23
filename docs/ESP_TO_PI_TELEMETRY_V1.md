# ESP to Pi telemetry specification v1.0

Document APEX-ESP-PI-TLM-001, 8 December 2026.
Scope: finalize the outgoing telemetry definition. This document changes no
actuator control, stop behavior, authority policy or manual-test settings.
The core 01/03 layout, CRC, 100 Hz rate and source-time semantics follow the
Perception Rev 2 decisions. Optional diagnostics are not claimed as jointly
approved. Pi-to-ESP commands/receipts are a separate interface review.

## Final outgoing stream

USB-to-UART via ESP connector marked COM, 921600 baud, 8N1. Binary bytes,
little-endian integers and IEEE-754 float32. One Pi owner: apex_esp_bridge,
using /dev/apex_esp once its udev alias is installed. JSON capture files are
created by the host decoder; JSON is not transmitted on this serial link.

| Stream item | Type | Bytes | Nominal rate | Role |
|---|---|---|---|---|
| Sensor data | 0x01 v1 | 54 | 100 Hz | IMU, encoder, speed, commanded steering, validity |
| Timing companion | 0x03 v1 | 42 | 100 Hz | Independent 64-bit acquisition/write times |
| Status | 0x11 v1 | 64 | 10 Hz and command responses | Boot identity, authority/output state, command result |
| Clock sync | 0x02 v1 | 14 | 1 Hz | ESP clock cross-check |
| Controller diagnostics | 0x14 v1 | 128 | Optional 10 Hz | Filtered acceleration, controller speed, PWM and warnings |

Each core report is one 54-byte data frame followed by its 42-byte timing
companion: 96 bytes every nominal 10 ms. Sequence is identical in both.
A receiver buffers arbitrary USB chunks; a read() is not a packet boundary.
Missing IMU or stopped wheels do not stop the stream. These are target rates,
not a new hardware timing guarantee. Rate selection remains 100 Hz initially.

## Quantities delivered to Perception

- IMU angular velocity x/y/z, rad/s, no bias removal.
- IMU acceleration x/y/z, m/s2, gravity retained, no bias/scale calibration applied.
- Accumulated signed motor-encoder counts, plus signed nominal wheel speed m/s.
- Commanded equivalent road-wheel angle in radians, left positive.
- Independent IMU data-ready, wheel latch, steering write and report times.
- Validity/presence flags, sequence and boot identity.

MT6701 is motor-mounted, 16384 counts/motor revolution. The nominal scale uses
8.27 motor revolutions/wheel revolution and 65 mm tyre diameter. Counts wrap;
calculate signed count differences modulo 2^32, not ordinary subtraction
across a wrap. A count wrap is not an ESP restart. Negative speed is reverse.
Direction comes from signed speed/count differences, not the sign of a wrapped
absolute count. Wheel speed is already converted to wheel m/s: the Pi must not
divide it by the gear ratio again. This identifies signed encoding in this hardware profile, without claiming
new direction-flag bits were approved. Loaded rollout still needs measurement.

Steering is the command actually passed to the servo API after software
limiting, not a measured physical wheel/servo angle. A successful write does
not prove movement or quantify mechanical delay. The current equivalent
range is +/-0.33161256 rad from the static wheel measurements.

## Data frame offsets (54 bytes)

| Byte offset | Encoding | Field |
|---|---|---|
| 0..1 | bytes | marker: A5 5A |
| 2..2 | uint8 | type: 0x01 |
| 3..3 | uint8 | version: 1 |
| 4..4 | uint8 | flags: validity and legacy indicators |
| 5..5 | uint8 | reserved: zero |
| 6..7 | uint16 | sequence: wrap modulo 65536 |
| 8..11 | uint32 | legacy_imu_us: low 32 bits; type-03 is authoritative |
| 12..23 | 3*float32 | gyro_xyz: rad/s, bias retained |
| 24..35 | 3*float32 | accel_xyz: m/s2, gravity retained |
| 36..39 | int32 | encoder_ticks: signed accumulated motor counts; modulo 2^32 differences |
| 40..43 | float32 | wheel_speed: m/s, forward positive |
| 44..45 | uint16 | wheel_age_us: saturates 65535 |
| 46..49 | float32 | steering_angle: commanded equivalent road-wheel radians; left positive |
| 50..51 | uint16 | steering_age_us: saturates 65535 |
| 52..53 | uint16 | crc: CRC over bytes 2..51 |

Validity byte bits: 0 IMU valid, 1 wheel valid, 2 steering valid,
3 legacy calibrating indicator, 4 legacy standstill indicator,
5 steering measured, 6 reset seen, 7 reserved zero.
Bit 3 currently marks a two-second startup settling interval, not actual
bias calibration or a certificate of stillness. Bits 4 and 5 stay zero in
the current deployment: zero counts do not prove rest, and there is no
physical steering feedback sensor. Never copy this byte into the Pi state
contract's flags: they are different bitmasks.

The legacy 32-bit IMU time wraps after about 71.6 minutes. Always use the
64-bit companion times for acquisition/freshness and Pi clock mapping.
A legacy fallback report timestamp before first IMU acquisition is not a
valid sample time; honor presence and validity.

## Timing frame offsets (42 bytes)

| Byte offset | Encoding | Field |
| 0..1 | bytes | marker: A5 5A |
| 2..2 | uint8 | type: 0x03 |
| 3..3 | uint8 | version: 1 |
| 4..5 | uint16 | sequence: same as data frame |
| 6..6 | uint8 | present: bit0 IMU, bit1 wheel interval, bit2 steering write |
| 7..7 | uint8 | reserved: zero |
| 8..15 | uint64 | report_us: ESP snapshot time |
| 16..23 | uint64 | imu_us: IMU data-ready source time |
| 24..31 | uint64 | wheel_us: count-latch endpoint; no half-window subtraction |
| 32..39 | uint64 | steering_us: last successful servo API write; not physical shaft response |
| 40..41 | uint16 | crc: CRC over bytes 2..39 |

IMU time is the data-ready edge. Wheel time is the end of the count window.
ESP does not subtract half the wheel window; Perception applies its correction
(about 5 ms for a 10 ms window). Steering time is the last successful API
write, not the next PWM edge or physical response time. Repeated successful
writes of an unchanged steering command keep it fresh. Outputs disabled
mean steering invalid and no current write timestamp.

All times are microseconds since this ESP boot. Report time is the snapshot;
Pi arrival time is separate host metadata. A retained timestamp must not be
advanced just because an old reading is retransmitted. A timestamp can remain
known while the sample is invalid. Before a source exists, its timestamp is
zero. Presence does not establish validity or sensor health.

## Integrity and pairing

Frames begin A5 5A and have fixed lengths determined by type/version.
CRC-16/CCITT-FALSE: polynomial 0x1021, initial 0xFFFF, no reflection, XOR-out
0. The final CRC is little-endian. The check vector 123456789 gives 0x29B1.
CRC covers all bytes between the marker and the CRC: data 2..51, timing
2..39, sync 2..11, status 2..61 and diagnostics 2..125.

Wait for boot identity from a CRC-valid status frame. Pair 01/03 by matching
sequence within that boot; discard/count corrupted, orphan or mismatched
pairs. Sequence wrap 65535 to 0 is normal. Boot nonce change or backwards
64-bit report time invalidates cached history; reconfirm the boot. The reset
flag is only a hint because its first packet can be missed.

Freshness is per sensor: only a strictly advancing source stamp creates a new
observation. A valid zero-count window is a fresh zero-speed observation.
Invalid values may appear as retained finite values or zero in the fixed
wire payload. Their validity bits prevent publication as fresh/parked data.
Decoder-facing JSON can represent invalid measurements as null.

A complete CRC-valid report and a valid sensor observation are different.
If receipts are later enabled, acknowledge transport pairs even if sensor
validity is clear. A receipt never means the estimator trusts the sample,
authorizes driving, or confirms actuator motion. Final receipt/stop policy
is outside this outgoing-data definition.

## Status frame offsets (64 bytes)

| Byte offset | Encoding | Field |
|---|---|---|
| 0..1 | bytes | A5 5A |
| 2,3 | uint8 | 0x11, version 1 |
| 4 | uint8 | Command/status result code |
| 5 | uint8 | Status flags below |
| 6 | uint8 | Outstanding acknowledged-pair count, 0..4 |
| 7 | uint8 | Reserved zero |
| 8..11 | uint32 | Boot nonce |
| 12..15 | uint32 | Last processed command sequence |
| 16..19 | uint32 | Session identifier |
| 20..23 | uint32 | Epoch identifier |
| 24..27 | uint32 | Response command ID |
| 28..31 | uint32 | Held/applied command ID |
| 32..39 | uint64 | ESP status report time, microseconds |
| 40..47 | uint64 | Control-state application time, microseconds |
| 48..51 | float32 | Commanded steering radians |
| 52..55 | float32 | Normalized output effort, not measured acceleration |
| 56..57 | uint16 | Saturated parser-error count |
| 58..61 | uint32 | TX-drop count |
| 62..63 | uint16 | CRC over bytes 2..61 |

Status flag bits: 0 session installed, 1 armed, 2 physical output adapter
ready, 3 output enabled, 4 link-loss indication, 5 receipt-watchdog capability;
6..7 reserved zero. Capability is descriptive, not permission to activate a
new safety policy. In the manual laptop profile, receipt capability is false
and outstanding count is zero. Invalid measurements and estimator trust must
still be evaluated independently.

Result codes, in numeric order 0..17: idle, installed, accepted, applied,
simulated, cancelled, revoked, bad_boot, replay, bad_context, bad_time,
bad_value, not_ready, not_armed, unknown_target, fault, expired, link_lost.
These identify current endpoint results; this telemetry specification does
not define a new emergency-stop bitmask or recovery policy.

## Sync frame offsets (14 bytes)

Bytes 0..1 A5 5A; byte 2 type 0x02; byte 3 version 1; bytes 4..11 uint64
ESP time in microseconds; bytes 12..13 CRC over 2..11. This clock cross-check
is not a sensor acquisition timestamp or a measurement of one-way USB delay.

## Status and optional diagnostics

Status provides boot nonce, sequence/session/epoch identifiers, command result,
last applied ID/time, commanded steering, normalized effort, output flags,
parser errors and TX drops. Its existing layout is defined in
CONTROL_PROTOCOL.md and control_link.py. A periodic status confirms current
boot identity even if the reset-marked data packet was missed. A command
result does not certify the physical motor/servo response.

Optional 0x14 diagnostics expose requested and estimated acceleration, target
speed, controller speed source, ESC/servo PWM, coverage, errors and firmware
profile. Measured acceleration here is encoder-derived, not vehicle-body
acceleration. Controller speed averages about 100 ms of observed segments;
it is not a substitute for a fresh core ~10 ms wheel latch. Acceleration
filters have additional delay; keep their fit times/validity separately.

The diagnostic layout is documented in MANUAL_PROFILE_11.md and
INTEGRATED_PROFILE_9.md; the maintained decoder is integrated_link.py.
The current laptop firmware sends it. For Pi deployment, explicitly support
its 128-byte layout or configure the Pi sender profile to omit it. Do not
silently repurpose type-01 or type-03 reserved fields. Timing v2/direction
flags and further extensions need peer acceptance.

Profile 11 identifies the manual-stop-only laptop build, not an approved Pi
safety build. Its outgoing data can be decoded for commissioning, but this
specification does not enable Pi watchdogs or change that manual behavior.

## ROS and state ownership

Perception maps source times to Pi time and publishes:
- /imu/data, sensor_msgs/Imu: raw scaled gyro/accel, bias/gravity retained.
- /vehicle/measured, ackermann_msgs/AckermannDriveStamped: speed and commanded
  road-wheel angle, with separate steering source time/validity retained by
  the bridge. A single ROS header cannot describe both source times exactly;
  final steering-time representation remains a joint integration detail.

Invalid/duplicate observations are not published as fresh measurements.
Perception applies wheel-stale at 50 ms, wheel LOST at 1 s and IMU LOST at
50 ms, with no standstill exception. These state rules are not wire validity
bits or an instruction to change the MCU's actuator behavior.

## Remaining release gates

Core message fields and encoding are frozen by this Embedded specification.
Confirm installed IMU axes before vehicle-frame imu_valid is enabled. Current
MPU settings are +/-4 g, +/-1000 deg/s, DLPF 3 (gyro 42 Hz, accel 44 Hz), with
nominal 1 kHz internal sampling and 100 Hz stream reporting latest samples.
Do not equate the stream rate to the internal sensor sampling rate.

Review any optional diagnostic extensions with the receiving team. Finalize
Pi-to-ESP command, receipt, fault and recovery rules separately. Validate the
real stream on the Pi with recorded source and receipt times, including
standstill, dropout, restart, chunking and corrupted/missing pairs. Existing
laptop captures are real commissioning evidence, not final Pi integration
or loaded vehicle acceptance. This document adds no automatic stop logic.

Machine-readable offsets and constants: ../config/esp_to_pi_telemetry_v1.json.
