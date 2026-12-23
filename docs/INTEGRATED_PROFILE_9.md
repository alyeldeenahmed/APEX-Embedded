# Integrated profile 9, laptop commissioning

The new sketch is firmware/integrated_car/integrated_car.ino. The older
telemetry_demo profiles remain available. Build with
python tools/build_firmware.py --integrated. Physical PWM is attached but
neutral/disarmed at boot. Host authority is created only after an explicit
operator A/S command and fresh stationary feedback.

The profile carries MPU-6050, motor-mounted MT6701, ESC and steering control.
Camera/LiDAR, ROS publication and vehicle-state estimation are outside it.

## Serial and command contract

921600 baud, 8N1. Keep one port owner. Standard 54-byte type-01 sensor,
42-byte type-03 timing, 14-byte sync, 64-byte type-11 status, 64-byte type-10
command and type-12 receipt layouts/CRCs are unchanged. Data/timing pairs
are 100 Hz; status and diagnostics 10 Hz; sync 1 Hz. CRC covers bytes between
the A5 5A marker and the final CRC. Receipts are required independent of
sensor validity. The existing four-pair receipt watchdog is unchanged.

Profile-specific proposal: for SET only, Request.target (offset 28) is a
monotonic nonzero acceleration-intent token, scoped to the installed session.
A new explicit A command advances it. Steering-only edits and 50 Hz command
refreshes retain it and the exact acceleration float. A new token captures
the current speed reference or explicitly requests a direction change at
rest. The same token with a different acceleration is rejected. Older tokens
are rejected. A held negative command and a steering edit cannot request
reverse. A direction request before the two-second dwell queues for up to
ten seconds while the host keeps the session alive. Revoke/expiry cancels it.

Legacy SET.target=0 supports forward operation with acceleration changes,
but cannot select reverse at rest. Once a nonzero token is used in a session,
zero/older tokens are rejected. This semantic extension is a laptop-test
proposal and is not represented as an agreement with Control or Perception.

Commands are created in ESP boot-relative time from fresh status, valid for
80 ms in the supplied client. The server accepts at most 100 ms. Command
refresh does not restart an acceleration ramp. Applied status means the
accepted control state has passed through an output service; it does not
mean the wheels have physically reached the target. A queued direction
intent is explicitly marked pending in diagnostics.

## Diagnostic extension 0x14, version 1

128 bytes total. All scalar fields little-endian. CRC16/CCITT-FALSE at 126,
covering 2..125. The extension is for this paired laptop client. Existing
standard sensor/timing layouts do not carry the filtered control estimate.

| Offset | Type | Meaning |
|---|---|---|
| 0 | 2 bytes | A5 5A |
| 2,3 | u8,u8 | 0x14,1 |
| 4 | u16 | Flags below |
| 6,7 | u8,u8 | Unacked pairs, motor fault code |
| 8 | u32 | Boot nonce |
| 12,20 | u64,u64 | Report time, controller speed source time |
| 28,36 | u64,u64 | Display acceleration fit start/end |
| 44..88 | 12 x f32 | Speed, target, requested acceleration, filtered display acceleration, filtered feedback acceleration, raw display slope, raw feedback slope, ESC us, servo us, steering rad, acceleration trim us, observed speed coverage |
| 92,96,100 | u32 | Encoder I2C errors, timing gaps, IMU read/config errors |
| 104,105,106,107 | u8 | IMU state, IMU fault, control state, IMU axes confirmed |
| 108,112,116,120 | u32 | Parser errors, TX drops, acceleration intent, profile=9 |
| 124 | u16 | Reserved zero |
| 126 | u16 | CRC |

Flag bits: 0 armed, 1 control-speed source fresh, 2 acceleration feedback
fresh, 3 output limited, 4 speed target limited, 5 direction pending,
6 stationary-neutral dwell ready, 7 display acceleration fresh,
8 a valid IMU sample seen within 50 ms, 9 current IMU sample valid/fresh
within the driver 5 ms check. Invalid float estimates are decoded as null
according to flags, even though the fixed wire fields retain finite numbers.
State/fault number tables are in integrated_link.py and integrated_car.ino.

## Sensor and control timestamps

Type-03 wheel time remains the strict ~10 ms count latch endpoint. A tracking
gap invalidates its window. The ~100 ms observed-segment controller speed
and filtered slopes have separate source times in the diagnostic extension.
They must not be relabelled as a fresh 10 ms Perception wheel sample. Held
values do not advance acquisition time. Source timestamps precede report time.
IMU timestamps are data-ready edge times. Sensor bias/gravity are retained.
Steering is the commanded equivalent road-wheel angle, never measured feedback.

## Verification and limits

See build/integrated-car-verification.json for software evidence. The profile
uses the broad standard 1000..2000 us signal range, 25 km/h forward and
10 km/h reverse target caps. Endpoints, gain tuning, brake response, achieved
speed, combined sensor jitter and loaded performance remain hardware work.
The finite pulse envelope is not a motor-current or battery protection circuit.
No future emergency-stop flags or ROS contract were silently adopted.
