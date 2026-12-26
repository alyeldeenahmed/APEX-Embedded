# V12 phase 1: parameters and model foundation

This release starts V12 development. **It is not driving firmware.** It contains
a read-only sensor collector, parameter register, offline calculation tools and
tested motor/acceleration model functions. V11 remains in `firmware/laptop_manual`.
V12 currently generates no motor or steering pulses and accepts no commands.

## Original V11 pin map

| Component | Connection |
|---|---|
| MT6701 | 3V3, GND, SDA GPIO10, SCL GPIO11; ANALOG/PWM unused |
| MPU-6050 | 3V3, GND, SDA GPIO8, SCL GPIO9, INT GPIO7, AD0 GND |
| ESC signal | GPIO4, reserved; disconnected during parameter collection |
| Servo signal | GPIO5, reserved; disconnected during parameter collection |
| ESP link | USB socket labelled COM/UART; COM3 on the existing laptop |

Do not use the opposite-header or R6 carrier map with this sketch. No sensor
pin was moved. Header numbers here mean printed GPIO labels.

## What we found from the manufacturer

Tamiya's 54358 page specifies a recommended 6.6-7.2 V range, 16,000 rpm and 10 A
at recommended load at 7.2 V. Its Japanese page describes 30 mN m at maximum
efficiency. **16,000 rpm is not no-load speed; 30 mN m is not stall torque.**
These numbers do not uniquely establish Rm, Kt, Ke or drivetrain efficiency;
they are not sufficient to qualify the model. Do not divide the differently
labelled torque/current figures and publish that result as a measured Kt.

Sources: [Tamiya Japanese specification](https://www.tamiya.com/japan/products/54358/index.html),
[English specification](https://www.tamiya.com/english/products/54358/index.html).
The motor manufacturer's voltage recommendation must be considered separately
from the ESC's 2S/3S compatibility. A full 2S battery is 8.4 V; that does not
change the motor's published recommendation. Parameter collection below uses
USB only, with traction power disconnected.

## Step 1 - obtain the fully assembled mass

Weigh the complete car with battery, decks, Pi, cooling, camera, LiDAR, ESP,
regulators, wiring and body as used for driving. Record kilograms and scale
resolution. The supplied 1.670 kg remains provisional until confirmed. Add
the actual result to `docs/v12/measurements_template.csv`; do not change the
motor-identified flag merely because a mass has been entered.

## Step 2 - collect sensor evidence without running the motor

1. Disconnect the motor battery and ESC/servo signal leads. Use USB to power
   the ESP/sensors. The sketch's lack of PWM is not a physical power disconnect.
2. Open Arduino IDE, then `firmware/v12_parameter_bench/v12_parameter_bench.ino`.
   Keep all its headers together in the same folder.
3. Select ESP32S3 Dev Module, COM3, 16 MB flash, QIO, OPI PSRAM,
   3 MB APP/FATFS partition and USB CDC On Boot Disabled. Core 3.3.0 is used.
4. Upload. Open Serial Monitor at **115200 baud** to check the JSON output.
   This collector is not V11's 921600-baud binary Pi stream.
5. Close Serial Monitor. Double-click `Record_V12_Parameters_COM3.cmd`.
   It records for 60 seconds and displays about one line per second.
6. Leave the car still first, then turn the motor shaft/drivetrain by hand if
   accessible. A healthy stationary encoder can report valid zero. No ACK or
   stale readings remain unavailable; they are not converted to zero.
7. Keep the JSONL and summary in `captures/`. No commands are written to the ESP.

If the earlier encoder no-ACK issue remains, this is a sensing/wiring/device
blocker. Do not start motor-model identification using unavailable speed.
The collector uses the existing driver and exposes errors/gaps instead of
claiming that a new model or renamed sketch fixes electrical communication.

For a terminal, from the package folder:

```powershell
python v12_parameter_recorder.py --port COM3 --seconds 60
python tools/v12_parameters.py status
```

Use the launcher if `python`/`py` is not on PATH. It uses the existing bundled
Python fallback. Optional `--mass-kg` and `--battery-voltage` recorder arguments
store manually measured metadata only; the ESP does not read those quantities.

## Step 3 - resistance Rm: initial power-off measurement

Disconnect the battery and both motor leads from the ESC. Never measure
resistance on a powered circuit. With a multimeter in resistance mode, first
short its probes together and record the lead/contact resistance. Measure
across the isolated motor terminals at at least eight stationary rotor
positions, turning the shaft between readings. Record every reading and the
meter resolution; do not silently discard high/low brush-contact readings.

Use the `resistance` subcommand with your actual probe-short and motor readings:

```text
python tools/v12_parameters.py resistance --lead-ohm YOUR_PROBE_READING --readings-ohm YOUR_READINGS
```

Replace placeholders with numbers. Results are provisional two-wire estimates.
If the motor resistance is comparable to meter resolution/lead uncertainty,
use a suitable low-resistance/Kelvin instrument or a supervised, current-limited
measurement setup. **Do not lock the motor and connect the LiPo to obtain stall
current or resistance.**

## Step 4 - Ke / Kt and motor-voltage measurements

The useful equation is `Ke = (V_motor - Rm * I_motor) / omega_motor`, with omega
in rad/s. It requires simultaneous, steady, forward motor-terminal voltage,
motor current and encoder speed, at several operating points. The motor must
be mechanically unloaded for the intended no-load characterization and the
test supply/instruments must suit the motor's current. A voltage-only regulator
with an advertised current maximum is not a verified current-limited supply.

Tamiya quotes 10 A at recommended load; startup/stall can differ. Do not place
an ordinary multimeter's current input in an unknown traction-current path.
Use a suitably rated instrument. Battery current differs from PWM motor
current; battery voltage differs from motor-terminal voltage. A generic DC
multimeter may also misread an ESC's chopped output. Prefer controlled DC
characterization or correctly rated differential motor-voltage instrumentation
with an appropriate current measurement setup.

The `back-emf` offline calculator takes actual measured values. It reports
Ke and the ideal SI relation Kt=Ke as **estimates**, not automatically approved
calibration. Brush voltage drop and losses need attention. Use rad/s units;
constants quoted per rpm or per krpm require conversion.

Current recordings contain PWM and encoder speed, without the necessary motor
voltage/current evidence. They cannot uniquely identify all motor constants.

## Step 5 - drivetrain efficiency and ESC mapping

Motor efficiency and drivetrain efficiency are different quantities. Eta_d
represents mechanical losses between motor shaft and tyre. A validated value
needs a suitable torque/power experiment, or an explicitly provisional estimate
checked against loaded ground data. No guessed value is released as measured.

The receiver pulse is not the ESC's internal switching duty. We must obtain
an effective forward voltage/pulse map before treating `1500+500*d` as valid.
The observed 1565 us startup threshold is not a measured voltage/duty point.
Braking and F/B/R reverse require their own states and measured behavior;
clipping voltage to 0..1 cannot implement those functions.

## V12 control design

The future controller accepts unchanged MPC `a_cmd = dvx/dt - r*vy`, directly
predicts motor voltage and adds feedback from corrected body CG acceleration.
It does not integrate a_cmd into a speed target. Yaw rate comes from correctly
oriented, bias-corrected gyro data; vy is not needed by this proposed inner-loop
route. Raw SI telemetry for Perception remains separate from internal control
corrections. MPU bias, axes, gravity/attitude compensation, source timing and
IMU position relative to CG must be qualified. The collector deliberately
marks body acceleration unqualified; raw ax is not automatically that estimate.

The model header includes a proper-rotation check, gravity and lever-arm
correction mathematics, invalid/stale-data rejection, voltage bounds and an
explicitly calibrated forward mapping function. It does not provide a tuned
acceleration feedback regulator, a validated attitude estimator, braking or
reverse release, or a physical output path. Model/test constants are synthetic.

The previous laptop `A 0` speed-hold command has different semantics from MPC
zero body acceleration while cornering. A separate manual HOLD mode will be
specified for V12; do not silently merge the two meanings. The intended 25 km/h
forward and 10 km/h reverse caps still require a separate speed supervisor.
Ground acceleration tracking cannot be validated with the wheels raised.

## Current completion and next gate

- Implemented: original-pin collector/recorder, parameter register/calculators,
  motor and body-acceleration model foundation, build profile and regressions.
- Missing measured inputs: full mass, actual voltage, Rm, Ke/Kt evidence, eta_d,
  ESC map, installed IMU calibration/attitude/CG position and reliable encoder.
- Not released: powered V12 control, automatic acquisition of motor electrical
  parameters, Pi command/diagnostic protocol extensions or ground performance.

Compile without uploading using `python tools/build_firmware.py --v12-parameters`.
Run `python -m unittest -v` and `python tools/validate_software.py` for software
checks (the C++ part needs g++). V11's firmware hashes remain a baseline check.
