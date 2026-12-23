# Full laptop integration, profile 9

This package runs on your laptop and ESP32. No Raspberry Pi or ROS is needed.
It combines the working V8 acceleration controller, steering, MPU-6050 and
motor-mounted MT6701. Use the new sketch and matching launcher together.

## 1. Connections

Disconnect the battery while checking wiring. ESP32 is powered by USB.

| Component pin | Connection |
|---|---|
| ESC signal (white) | ESP GPIO4 |
| ESC signal ground (black) | ESP GND |
| ESC red BEC lead | Insulated when using the separate servo supply; never ESP 3V3 |
| ESC battery + / - | 2S battery through the existing suitable fused power wiring |
| ESC motor outputs | Brushed motor leads, with your verified forward orientation |
| Servo signal | ESP GPIO5 (the new integration pin, not old GPIO15) |
| Servo power + | Your measured regulated 6 V servo supply |
| Servo ground | Supply ground and ESP GND |
| MPU VCC | ESP 3V3 |
| MPU GND, AD0 | ESP GND (I2C address 0x68) |
| MPU SDA / SCL / INT | GPIO8 / GPIO9 / GPIO7 |
| MPU XDA, XCL | Unconnected |
| MT6701 VDD / GND | ESP 3V3 / GND |
| MT6701 SDA / SCL | GPIO10 / GPIO11, I2C address 0x06 |
| MT6701 ANALOG/PWM | Unconnected |
| Laptop | USB data cable to ESP connector marked COM; COM3 |

Join signal grounds. Keep servo and motor supply currents out of the ESP's
3V3 rail. Keep the Pi disconnected for this test. The camera and LiDAR belong
to the Pi and are outside this ESP-only commissioning package.

## 2. Upload

1. Extract the ZIP into a NEW folder. Keep motor battery disconnected.
2. Open firmware/integrated_car/integrated_car.ino in Arduino IDE.
3. Select ESP32S3 Dev Module, COM3, flash 16 MB, QIO, OPI PSRAM,
   USB CDC On Boot Disabled and 3 MB APP / FATFS 16 MB partition.
   This firmware was compiled with Espressif ESP32 core 3.3.0.
4. Upload. Close Arduino Serial Monitor and all older COM3 programs.
5. Keep all wheels raised for the first combined test, with the battery
   disconnect accessible. ESC MODE remains F/B/R.
6. Double-click Start_Integrated_COM3.cmd. Do not open an Arduino .ino to
   start the console. The launcher opens the laptop terminal program.
7. Check that sensor readings appear. Connect the motor battery and turn ESC
   on while observing stationary wheels. Servo pulses stay off until a command.

The binary serial baud rate is 921600. The launcher selects this automatically.
Arduino Serial Monitor will show binary characters and cannot command this profile.
Python and bundled pySerial are used by the launcher, as in the earlier tests.

## 3. Commands

| Command | Meaning |
|---|---|
| S 0 | Enable at neutral motor output and centre steering |
| S 0.1 | Positive commanded road-wheel angle in radians, left |
| SD 10 | Command steering +10 degrees, equivalent to S 0.174533 |
| SD -10 | Command steering right 10 degrees |
| A 0.2 | Signed acceleration request +0.2 m/s2 |
| A -0.2 | Signed acceleration request -0.2 m/s2 |
| A 0 | Hold recent measured speed; near zero, stay stationary |
| STOP | Disarm, ESC neutral and servo pulses disabled |
| QUIT | Request stop, save JSON and close |

No ARM command is needed from you. The laptop installs a session, arms it and
refreshes commands automatically after an explicit A or S command. Startup
requires working sensors and two seconds of stationary neutral, handled
automatically. A pending startup cancels after ten seconds if not ready.
A and S are independent: changing steering keeps the acceleration request;
changing acceleration keeps the steering target. Commands persist until
replaced, stopped, speed-limited or faulted. A fault needs a new explicit start.

Positive acceleration increases forward speed or slows reverse motion.
Negative acceleration slows forward motion or increases reverse speed.
A held deceleration command stops at zero. Only a NEW A command at rest can
request the opposite direction, after the automatic stationary neutral dwell.
Steering edits and periodic refreshes do not request reverse.

## 4. First combined run

1. Enter S 0, then SD 5, SD -5 and S 0. Check the expected wheel direction.
2. Enter A 0.2. At about 2 km/h enter A 0, and briefly observe speed hold.
3. Enter A -0.1 to request gentle forward deceleration. Observe the ramp.
4. Enter STOP. Save the record with QUIT when finished.
5. For a separate reverse test, start at stationary neutral and enter a NEW
   A -0.2. Enter A 0.2 to slow reverse motion. Begin at low speed.

The newly widened PWM range has not been tested on the car. Start with this
low-speed run; this package does not certify full-speed operation.

## 5. Limits and controller behavior

- Forward speed target ceiling 25 km/h (6.94444 m/s).
- Reverse speed target ceiling 10 km/h (2.77778 m/s magnitude).
- Actual-speed fault thresholds 27 km/h forward, 12 km/h reverse; fault
  requests neutral, which is not a guaranteed stopping distance.
- The old 1650 us test ceiling is removed. Configured ESC signal endpoints
  are 1000..2000 us. These are standard candidate signal endpoints, not
  measured full-throttle endpoints or a motor-current limit. Feedback can
  use this envelope, with PWM slew limiting and anti-windup.
- Acceleration inputs remain -0.5..+0.5 m/s2 for current tuning.
- Steering range is +/-0.33161256 rad, equivalent +/-19 degrees using the
  mean of the measured left/right front-wheel angles. PWM 1250 left,
  1500 centre, 1750 right. The individual inside wheel reached 20 degrees.
- Steering software slew is 1 rad/s, a proposed command limit rather than
  a measured physical servo rate. The signal frequency is 50 Hz.

Acceleration feedback adjusts PWM along with the speed-ramp controller.
Deceleration follows the decreasing target under drive first. When reducing
drive is insufficient, forward brake entry checks coasting before starting
near neutral and progressively changing PWM. Brake strength follows measured
acceleration error within the configured ESC envelope. Excess deceleration or
a braking interval over eight seconds aborts to neutral. Reverse deceleration
reduces reverse drive and ultimately coasts; active braking while reversing
has not been characterized. Exact brake/acceleration gains and loaded response
remain uncalibrated. A requested acceleration may be unattainable.

The speed ceilings are controller targets, not a guarantee against transient
overshoot. Speed is nominal from 65 mm tyre diameter and stock 8.27:1 gears.
Slip, tyre deformation and magnet errors require independent validation.

## 6. Readings and files

The console refreshes twice per second; underlying sensor telemetry is 100 Hz.
It shows m/s and km/h, target, requested acceleration, filtered measured and
feedback acceleration, ESC PWM, steering command/PWM, states and faults.
The encoder display also includes motor RPM, accumulated signed counts and
observed feedback coverage. IMU acceleration is m/s2 including gravity; gyro
is rad/s including bias.
No IMU bias or accelerometer calibration is subtracted. IMU settings are
+/-4 g, +/-1000 deg/s and DLPF setting 3 (gyro 42 Hz, accel 44 Hz).

The installed IMU-to-vehicle rotation is still unconfirmed in configuration.
Sensor-frame values are visible for commissioning. Do not treat their axes
as the vehicle frame until that transform is confirmed. The valid bit in the
standard IMU packet remains off for unconfirmed axes; availability is shown
separately. A missing or stale sensor is labelled unavailable, not zero.

Allow approximately 1-2 seconds after a change before comparing settled
acceleration readings. Feedback filtering adds about 0.4 seconds of delay,
display filtering about 0.6 seconds. These are estimator delays, not measured
motor/ESC delays. Raw slopes remain in the recording.

New files are saved under captures as integrated_*.jsonl continuously and
integrated_*.json on exit. They include sensor frames, acquisition timestamps,
controller diagnostics, command replies and your entered commands.

## 7. Existing stop behavior

The laptop acknowledges every complete data/timing pair. Four outstanding
pairs revoke the session and stop outputs. A 40 ms transmit-stall guard,
80 ms refreshed command deadline, encoder loss, 50 ms IMU dropout, wrong
direction, overspeed, no motion under drive and PWM faults also stop locally.
An isolated missed IMU sample invalidates that sample; IMU dropout stopping
uses the age of the last valid sample. The task watchdog covers loop stalls.
STOP and faults suppress steering pulses; mechanical holding then depends
on the servo. Neutral can coast. A 0 is speed hold, not emergency stop.
Future team emergency flags remain to be agreed. Existing local stops remain.

The firmware, console and software regression checks pass. Full combined
hardware timing, broad ESC endpoints, braking and loaded response still need
this commissioning run. Details for maintainers are in docs/INTEGRATED_PROFILE_9.md.
