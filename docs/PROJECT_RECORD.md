> Current documentation release restores ORIGINAL V11 pins: encoder 10/11, MPU 8/9/7, ESC 4, servo 5. Opposite-header and R6 mappings below are historical/alternative configurations. See the [full report](reports/APEX_Embedded_Full_Technical_Report.md) for the version and evidence register.

# APEX Embedded project record

Documentation baseline: original V11 restored for this report release. Separate wiring variants remain documented.
This is the living engineering record. Historical reports remain available, but
their pins, hardware choices and validation status can differ from this baseline.

## 1. Purpose and responsibility

APEX is a Tamiya TT-02 autonomous RC car. Embedded reads the IMU and motor encoder,
timestamps observations, calculates nominal wheel speed, sends telemetry and
executes steering and acceleration requests. Embedded owns acceleration-to-ESC
conversion and actuator calibration. Perception owns estimation, source-clock
mapping and the sole Pi serial bridge. Control owns MPC requests and its vehicle
model. Aly also owns mechanical installation and vehicle power design.

An implementation, a passing software test, a bench observation and joint team
approval are separate evidence categories. This document does not declare the
complete car validated or ready for autonomous driving.

## 2. Current components

| Component | Current baseline | Qualification / limitation |
|---|---|---|
| Microcontroller | ESP32-S3 DevKitC-1 N16R8 | 16 MB flash, 8 MB octal PSRAM; generic ESP32S3 Arduino target |
| Computer | Raspberry Pi 5 | Owner reports successful reception/decoding of ESP messages |
| IMU | MPU-6050 breakout | Actual data recorded; recurring I2C faults remain unresolved |
| Encoder | Motor-mounted MT6701 I2C module | VDD, GND, SDA, SCL, ANALOG/PWM; signed angle changes; intermittent read failures |
| ESC | THW-1060-RTR brushed | Owner label: 2-3S LiPo, 6 V / 3 A switching BEC; tested F/B/R mode |
| Motor | Tamiya RS-540 Torque-Tuned 54358 | Previously identified model; suppression capacitors not confirmed on actual unit |
| Steering | Carson CS 6 Reflex metal-gear servo | Static wheel endpoints measured; dynamic response remains unmeasured |
| Chassis / gearing | TT-02, original gears | Nominal 8.27:1 motor-to-wheel ratio; 65 mm tyre diameter |
| Battery | Purchased 2S LiPo, label 5200 mAh | Owner measured 8.4 V charged; supersedes earlier 7000-9000 mAh proposal |
| Pi peripherals | Camera Module V2, cooling fan, LiDAR | Exact current LiDAR/adapter revision requires confirmation |
| Pi supply | Battery-fed step-down to 5 V, fuse proposed | Exact regulator and interface not finalized; fuse alone is not overvoltage protection |

A3144E and TCRT5000 were earlier encoder alternatives, not the current integrated
encoder. LM2596S was discussed for bench use; it is not a qualified full-system
Pi supply or traction supply.

## 3. System architecture

```mermaid
flowchart LR
  IMU[MPU-6050] -->|I2C and data-ready| ESP[ESP32-S3]
  ENC[MT6701 motor encoder] -->|Separate I2C bus| ESP
  ESP -->|PWM| ESC[THW-1060-RTR]
  ESC --> MOTOR[Brushed motor]
  ESP -->|PWM| SERVO[Steering servo]
  ESP <-->|USB-to-UART binary stream| PI[Pi: sole serial owner]
  PI --> PER[Perception estimator]
  MPC[MPC Control] --> PI
  CAM[Camera and LiDAR] --> PI
```

The motor encoder acquisition uses a separate bus/task from the IMU. Encoder
segments are accepted only with bounded acquisition intervals; loss of an
unambiguous angle history cannot be repaired by inventing movement through a gap.
The controller uses a longer observed-speed window for smoother feedback than
the short core telemetry window. Filtering adds delay and is recorded separately.

## 4. Original V11 and separate opposite-header wiring

The ORIGINAL column applies to the current `firmware/laptop_manual` baseline.
The opposite-header column describes the alternative previously tested with loose
wires. R6 has a third map in the full report. Do not combine maps. Numbers are
printed GPIO labels.

| Function | Original V11 - current default | Opposite-header variant |
|---|---:|---:|
| Encoder SDA | 10 | 1 |
| Encoder SCL | 11 | 2 |
| IMU SDA | 8 | 39 |
| IMU SCL | 9 | 40 |
| IMU data-ready INT | 7 | 21 |
| ESC PWM | 4 | 41 |
| Servo PWM | 5 | 42 |

Encoder VDD and MPU VCC use the tested 3.3 V supply; grounds join ESP ground.
MPU AD0 connects to ground (0x68), XDA/XCL remain unused. MT6701 default address
is 0x06; ANALOG/PWM stays unused. SDA/SCL pull-ups must go to 3.3 V; inspect
onboard resistors before adding more. GPIO19 is unused. GPIO35-37 are avoided
for octal memory; GPIO38/48 for revision-dependent LED use; GPIO43/44 for UART0.
GPIO39-42 cannot simultaneously serve an external JTAG debugger.

The fixed 3.3 V header pins do not move. Power the ESP through its COM USB
connector from the Pi, with a data cable. Do not add the ESC's 6 V BEC to ESP
5 V/3.3 V. Servo power returns directly to its selected 6 V source, with common
signal ground. Do not join separate servo regulator and BEC positive outputs.
See [complete revision instructions](V11_OPPOSITE_HEADER.txt).

## 5. IMU acquisition

Configuration: +/-4 g accelerometer, +/-1000 degrees/s gyro, DLPF setting 3
(gyro 42 Hz, acceleration 44 Hz), nominal internal sample rate 1 kHz. The paired
100 Hz stream reports latest acquired observations. Units are m/s2 and rad/s.
Gravity and gyro bias are retained for Perception; scaled SI data is not the
same as unconverted register counts.

The driver performs nonblocking initialization, identity/configuration checks,
data-ready capture, periodic register audits and recovery. State 4 means ready;
fault 1 means bus communication failure. Axes-confirmed is an independent
installation gate and is not proof of electrical health.

Early stationary captures returned plausible readings but also recoveries and
configuration/bus faults. A later screenshot showed repeated ready-to-retry
transitions. Earlier verbal acceptance is therefore not evidence of sustained
fault-free operation. Repeat reliability and axes checks after final mounting.

## 6. Encoder and speed

MT6701 resolution is 16384 counts/motor revolution. The nominal conversion is:

`wheel_speed = motor_revolutions_per_second * pi * 0.065 / 8.27`

Motor-to-wheel scale is already applied in ESP telemetry. The Pi must not apply
gearing a second time. The configured encoder sign is -1 for the tested mounting;
verify it after any magnet or mechanical change. Counter differences use modulo
2^32 arithmetic across wrap. A counter sign alone is not direction.

Core wheel windows are nominally 10 ms. Controller speed averages approximately
100 ms of observed segments. Monitoring can distinguish measured, short-window,
held and unavailable values; none may falsely renew freshness. A valid fresh
zero window is zero speed; an invalid or missing source is not parked.

The latest provided screenshot showed increasing encoder read-error counters
and unavailable speed. Mechanical magnet alignment, electrical integrity and
software scheduling remain candidates; a screenshot does not establish the cause.

## 7. Steering measurements

| Pulse | Actual left-front wheel angle | Actual right-front wheel angle |
|---|---:|---:|
| 1250 us | 20 degrees | 18 degrees |
| 1500 us | 0 degrees | 0 degrees |
| 1750 us | 18 degrees | 20 degrees |

Owner identified 1250 us as left and 1750 us as right and retained these as safe
working endpoints. Equivalent road-wheel angle uses the mean, 19 degrees or
0.33161256 rad; signed limits are +/-0.33161256 rad, left positive. Individual
wheel maximum 20 degrees is 0.349066 rad. These quantities are not interchangeable.
Servo shaft rotation was reported as approximately 25 degrees at the endpoints.
Intermediate mapping is approximated. Steering rate, loaded lag, backlash and
physical response delay were not measured by these static readings.

## 8. Acceleration control and ESC commissioning

Owner confirmed 1500 us neutral stopped the raised wheels, increasing pulse
width gave forward rotation, approximately 1563-1564 us started inconsistently,
and 1565 us gave repeatable starting in the reported trials. This is a bench
deadband observation, not a universal loaded threshold.

Automatic pulse sweeps and JSON recordings preceded closed-loop acceleration
development. Acceleration requests integrate a speed reference; speed feedback,
feedforward and correction determine PWM. A zero acceleration request holds the
speed reference when moving and requests stationary hold near zero. Braking and
reverse-entry sequencing account for the F/B/R ESC mode. Sign/state semantics
must remain explicit; negative acceleration is not unconditional permission
to reverse during autonomous operation.

V11 adds continuous PWM handoff on acceleration changes, startup take-up and
averaged direction checks. Reference caps are 25 km/h forward and 10 km/h reverse.
The configured 1000-2000 us signal envelope is not a measured traction-current
or physical acceleration limit. Airborne wheel acceleration cannot certify body
acceleration on the ground. Loaded acceleration/deceleration tracking and MPC
actuator-model parameters still need measured runs.

## 9. Firmware modes and stop policy

| Profile | Purpose | Communication / feedback behavior |
|---|---|---|
| Manual V11, `laptop_manual` | Explicit laptop commissioning mode | Manual STOP; receipt/deadline automatic stops disabled; unusable feedback can hold last PWM |
| Integrated profile 9, `integrated_car` | Separate integration implementation | Retains its configured receipt, timing and fault checks; own pin configuration |
| `telemetry_demo` vehicle modes | Earlier commissioning/protocol reference | Separate gates/configuration; not a replacement for current V11 wiring |

In V11, closing a console or losing USB does not guarantee a motor stop while
the ESP remains powered. Use explicit STOP and motor-power disconnection for
commissioning. This manual policy has not become an approved autonomous Pi
safety policy merely because the Pi can decode telemetry.

## 10. ESP-to-Pi interface and team agreements

USB-to-UART COM connector, 921600 baud, 8N1, binary fixed-length frames,
little-endian integers, float32. Core: 0x01 data (54 bytes) plus matching 0x03
timing (42 bytes), 100 Hz. Status 0x11 is 64 bytes, nominal 10 Hz; sync 0x02
is 14 bytes, 1 Hz. Optional 0x14 diagnostics are 128 bytes, nominal 10 Hz;
the supplied decoder supports them, but operational peer acceptance is separate.

CRC-16/CCITT-FALSE covers bytes after A5 5A and before the checksum. Pair within
a confirmed boot by sequence. Preserve independent IMU data-ready, wheel-latch
endpoint and servo API-write timestamps. A successful API write does not measure
physical actuator response. Perception applies half-window wheel delay itself.

Perception owns `apex_esp_bridge`, the sole serial port process, and planned
`/dev/apex_esp`. Agreed outputs: `/imu/data` (`sensor_msgs/Imu`, raw scaled SI)
and `/vehicle/measured` (`AckermannDriveStamped`, speed and commanded road angle).
Invalid/duplicate sensor observations are not published as fresh. Pi wheel stale
threshold is 50 ms, wheel LOST 1 s, IMU LOST 50 ms, without a standstill exception.

Owner reports the Pi decoder connection test succeeded. Captures and Pi metadata
are still needed in the evidence register. This validates reception at the
reported test scope, not command round trips, clock mapping, ROS or stop behavior.
See [exact frame reference](ESP_TO_PI_TELEMETRY_V1.md).

## 11. Power, interference and assembly

Separate fused traction/electronics branches from the 2S source. Identify exact
regulator, power connector, wire gauge, DC switch, fuse curves and cutoff before
releasing the power harness. A fuse limits overcurrent consequences; it does not
prevent a failed regulator from applying excessive voltage to the Pi.

Ordinary unrated Dupont jumper contacts are not a qualified Pi 5 A power feed.
Use a rated power interface with short suitable copper conductors. Keep motor
and servo high-current returns out of the ESP ground header paths.

Motor-terminal 100 nF ceramic suppression, local sensor decoupling and I2C
pull-ups have been proposed. Actual onboard components must be checked before
duplication. The THW manual lists a capacitor module, but the exact visible
part's connections have not been verified. Regulator output capacitance and
additional filters depend on the selected regulator's stability requirements.
Earlier crowbar/PCB drawings are proposals, not qualified fabrication releases.

Mount the IMU rigidly in a known orientation, away from concentrated heat and
vibration. It does not require an unobstructed view. Record final sensor/axle
positions in one shared geometry file for Perception.

## 12. Verification and next work

See [evidence and open tests](PROJECT_VERIFICATION.md) and
[remaining work and team decisions](PROJECT_REMAINING_WORK.md).
The original V11 sketch compiled on the installed ESP32 3.3.0
core. All 83 Python tests passed during this documentation/update session.
No hardware was flashed or operated while preparing these changes.

The next physical priority is a disarmed, motor-unpowered sensor reliability
capture after rewiring. Follow with final power qualification, loaded actuator
measurements, Pi command/receipt integration and the jointly approved stop policy.
