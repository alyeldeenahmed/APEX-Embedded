> Current V11 pin revision: encoder SDA/SCL 1/2; IMU SDA/SCL/INT 39/40/21; ESC 41; servo 42. See [rewiring instructions](docs/V11_OPPOSITE_HEADER.txt). Older extracted ZIPs retain their original map.

# Manual laptop test V11 - no Pi

This is the separately requested manual-stop-only test mode. It requires the
NEW firmware/laptop_manual/laptop_manual.ino sketch and matching launcher.
The normal integration profile remains firmware/integrated_car, profile 9.

## Read before powering the motor

There is NO automatic software disarm in this test profile. Pi receipts,
command expiry, sensor-fault stops, no-motion stops and the application
watchdog stop/reset are disabled. Speed-target limits remain 25 km/h forward
and 10 km/h reverse, with the configured 1000..2000 us signal envelope.

If feedback is unusable, the controller holds its last PWM output and reports
an unavailable/hold warning. It cannot guarantee acceleration or speed limits
without valid feedback. With the ESP still powered, a closed terminal, frozen
laptop or lost USB communication does NOT stop the car. A board reset or power
loss can still interrupt output physically. Use raised wheels for this mode,
keep motor-power disconnection accessible and enter STOP before leaving it.
This mode is not the final Pi or road-operation safety configuration.

## Upload and start

1. Disconnect motor battery. Extract this ZIP into a NEW folder.
2. Open firmware/laptop_manual/laptop_manual.ino in Arduino IDE. Keep all
   headers in the same sketch folder.
3. Use ESP32S3 Dev Module, COM3, 16 MB flash, QIO, OPI PSRAM, USB CDC On Boot
   Disabled and 3 MB APP / FATFS partition. Verified with ESP32 core 3.3.0.
4. Upload, then close Arduino Serial Monitor and all older COM3 windows.
5. Keep wheels raised and open Start_Integrated_COM3.cmd. It opens the laptop
   console at 921600 baud. Connect motor battery and switch ESC on.
6. Confirm the MANUAL LAPTOP TEST v11 banner and profile-11 sensor readings.
   Older profile-9 firmware cannot be used for this manual mode.

There is no ARM command for you to enter. An explicit A or S command starts
an internal session after automatic neutral preparation. No recurring command
or acknowledgement is required for the ESP to keep running its controller.
The laptop does not intentionally assert DTR/RTS reset lines on serial open.

## Commands

| Command | Meaning |
|---|---|
| S 0 | Centre steering; preserve acceleration request |
| S 0.1 | Command left road-wheel angle 0.1 rad |
| SD 5 / SD -5 | Command left/right 5 degrees |
| A 0.2 | Signed acceleration +0.2 m/s2 |
| A -0.1 while forward | Request forward deceleration -0.1 m/s2 |
| A 0 | Hold measured speed; near zero, remain stationary |
| STOP | EXPLICIT neutral and disarm; servo pulses disabled |
| QUIT | End recording/close port ONLY. Does NOT send STOP. |

Changing steering preserves acceleration; changing acceleration preserves
steering. Positive acceleration slows reverse motion and negative acceleration
increases reverse speed. A held deceleration remains at zero; only a NEW A
command after stationary neutral requests the opposite direction.

Recommended sequence on stands: S 0, SD 5, SD -5, S 0, A 0.2. At about
2 km/h enter A 0, then A -0.1. Enter STOP and confirm output disabled before
QUIT. STOP requests ESC neutral; the car can coast. It does not cut power.

Reattaching a host session preserves existing ESP output. A steering-only
command on reconnect preserves the existing acceleration command. A failed
reverse-entry attempt holds its last candidate pulse and warns until a new
explicit acceleration command or STOP. Do not assume a failed test disarmed.

## Wiring

| Component pin | ESP/supply connection |
|---|---|
| ESC signal / signal ground | GPIO4 / common GND |
| ESC red BEC lead | Insulated when using the separate servo supply |
| ESC battery inputs / motor leads | Existing 2S supply wiring / motor |
| Servo signal / power / ground | GPIO5 / measured regulated 6 V / common GND |
| MPU VCC / GND / AD0 | 3V3 / GND / GND |
| MPU SDA / SCL / INT | GPIO8 / GPIO9 / GPIO7 |
| MPU XDA / XCL | Unconnected |
| MT6701 VDD / GND | 3V3 / GND |
| MT6701 SDA / SCL | GPIO10 / GPIO11 |
| MT6701 ANALOG/PWM | Unconnected |
| Host | Laptop USB data cable to ESP COM connector, COM3 |

Never apply servo 6 V or ESC BEC power to ESP 3V3. The Pi stays disconnected.
Camera and LiDAR are outside this ESP-only test.

## Measurements

The console shows speed in m/s and km/h, motor RPM, encoder counts/coverage,
requested and filtered acceleration, ESC PWM, steering angle/PWM, IMU values,
and warnings. Telemetry is 100 Hz; display updates twice per second.
Sensor snapshots, command transmissions and input commands are captured to
captures/integrated_*.jsonl and a JSON file on exit.

IMU settings: +/-4 g, +/-1000 deg/s, DLPF 3 (gyro 42 Hz, accel 44 Hz).
Values retain gravity and bias. Installed sensor-to-vehicle axes remain
unconfirmed; sensor-frame readings are displayed with that label.
Nominal speed uses a 65 mm tyre and 8.27:1 motor-to-wheel gearing.
Steering uses 1250/1500/1750 us, +/-0.33161256 rad equivalent road-wheel angle.
Acceleration input range remains +/-0.5 m/s2 for the existing tuning.

Acceleration filtering is retained, with approximately 0.4 s feedback and
0.6 s display delay. Allow 1-2 seconds after command changes for comparison.
Raw slopes remain recorded. Missing readings are unavailable, not valid zero.
The broad PWM endpoints, braking response and loaded gains need validation.

## Cause of V9's early stop

The recordings ended with set returned not_armed while IMU/encoder values
and receipt traffic were healthy. In the 01:16:21 recording, sequence 27's
lease was based on the earlier 6,970,157 us status plus 80,000 us. The next
request arrived at 7,052,222 us, about 2.065 ms after the inferred lease end.
The old laptop loop waited an additional 20 ms after each response.

The client now has a separate serial worker and includes response time in
periodic scheduling for normal profiles. In this explicit manual profile,
command lifetime and receipt enforcement are disabled entirely; commands
persist without refresh. No STOP is sent automatically on error or exit.

## V11 controller adjustments from the 01:58:22 recording

Changing acceleration now preserves the current PWM contribution and
recalculates integral correction for the new measured-speed reference.
A 0, gentler braking and stronger braking no longer discard the learned
output contribution. Reverse-entry handoff also preserves its successful
pulse. A steering-only change still leaves the acceleration intent untouched.

Forward startup approaches the below-start region (1560 us), then increases
output slowly according to requested acceleration (2..10 us/s take-up rate).
The speed reference remains at zero during take-up, preventing a large error
from building before the motor moves. After two advancing speed observations
confirm movement above 0.04 m/s, the ramp starts from measured speed with a
continuous output handoff. Startup may take longer, especially under load.
No timeout or automatic disarm was added. A new A 0 cancels take-up.

Direction holds use the averaged encoder speed. An isolated opposing 2 ms
reading raises SHORT_DIRECTION_NOISE without pausing reference updates.
Consistently opposing averaged motion still holds the last output as before.
This does not repair encoder/magnet distortion; raw readings remain logged.

The forward feedforward table has a provisional high-speed anchor from the
latest capture: final two seconds of the +0.2 run, mean 6.623795 m/s at
1705.13596 us. Its mean filtered acceleration was still 0.0375 m/s2, so this
is a near-steady estimate, not a completed static or ground calibration.
The table continues smoothly beyond the last point within 1000..2000 us.

Synthetic models showed a much smaller initial deceleration transient after
A -0.1. They do not certify physical tracking. Run the next low-speed test
with raised wheels: A 0.2, A 0, A -0.1, STOP, then QUIT. Preserve the JSON
for comparison. Reverse control and loaded response also need another run.
