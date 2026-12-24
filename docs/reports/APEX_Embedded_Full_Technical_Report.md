# APEX Embedded System - Full Technical Report

**Document:** APEX-EMB-TECH-001 | **Revision:** 1 | **Evidence review:** 24 December 2026  
**Project owner:** Aly / Embedded, mechanical and power  
**Release scope:** Original manual V11 software baseline, selected clean measurements, design record and team handoff

This report records the work completed from component selection to firmware and test tools. It separates design choices, implemented behavior, actual measurements and work still requiring validation. All measurement tables and plots use selected fault-free readings or explicitly identified actual static measurements. Raw captures remain unchanged. White page backgrounds are used throughout.

## 1. Executive summary

The embedded system acquires a motor-mounted magnetic encoder and an MPU-6050, converts their outputs into signed wheel-equivalent speed and raw scaled inertial quantities, and produces motor and steering signals. The Raspberry Pi receives binary telemetry and runs the higher-level Perception and Control interfaces. Embedded remains responsible for converting requested acceleration into ESC output.

Completed work includes component selection, multiple wiring revisions, a single-sided carrier PCB design, MPU-6050 and MT6701 acquisition, timestamped binary telemetry, host decoding and recording, command/session handling, steering mapping, an acceleration controller, individual bench procedures, integration tools and regression tests. The default laptop firmware in this release is restored to the original V11 archive, with its original GPIO map and unchanged firmware bytes. Source hashes identify that baseline.

Actual static steering measurements establish a centre at 1500 µs and accepted endpoints at 1250/1750 µs. The front-wheel measurements correspond to a commanded equivalent road-wheel range of ±19° (±0.331613 rad). ESC observations establish 1500 µs neutral and repeatable raised-wheel forward startup near 1565 µs under the observed test conditions. These results do not measure loaded actuator delay or physical steering rate.

The filtered diagnostic dataset contains **7,162 selected readings**, including **4,643 moving readings**. The recorded profiles are 9, 10 and 11. The moving observations come from profiles 9/10; the 92 selected V11 readings are stationary. The report therefore does not claim that the supplied recordings prove V11 driving performance. Clean stationary MPU records provide bias/noise observations while retaining gravity and gyro bias in the transmitted data.

Current local Python regression tests pass. Original V11 compiles for ESP32-S3 N16R8. The fresh GitHub workflow also passed the C++ models, packet compatibility, receipt round-trip and all ten ESP build configurations. The tested revision and run are recorded in section 16 and the evidence directory. These are software checks. Encoder reliability after the latest assembly, installed IMU axes, ground-loaded acceleration tracking, actuator timing and Pi power qualification remain open.

## 2. Objectives and responsibilities

The project uses a Tamiya TT-02 platform for an autonomous RC car. The embedded work provides sensor acquisition, actuator interfacing and an explicit boundary between the microcontroller and the Pi. The owner also handles mechanical arrangement and power distribution, so this report includes those designs and their present limits.

| Owner | Responsibility | Output to other teams |
|---|---|---|
| Embedded | MCU firmware, acquisition, timestamps, PWM, acceleration-to-ESC conversion, diagnostics | Firmware, wiring map, binary protocol, logs, actuator limits and measured timing |
| Mechanical / power | Mounts, cable routing, battery and regulators, protection, final geometry | Common reference geometry, installed orientation, qualified supply and harness |
| Perception | Sole Pi serial owner, clock mapping, ROS publication, estimation and freshness policy | Mapped acquisition stamps, vehicle state and validity for Control |
| Control / MPC | Steering and longitudinal acceleration requests, controller model and command use | Defined command semantics and agreed operational behavior |
| Joint agreement | Command/status ROS relay, reconnect/rearm and emergency behavior | A versioned interface and integration acceptance record |

The MCU does not run ROS, localisation, the vehicle-state estimator or MPC. A valid sensor message is not permission to drive. Software model tests do not certify electrical protection, road safety or loaded performance.

The supplied v0.1 documents were the initial baseline. Missing details were proposed during development. The supplied state contract v0.4 and subsequent Perception replies refined timing, freshness and data interpretation. Their requirements are recorded as interface inputs; approval of one interface does not automatically approve every firmware mode.

## 3. Component selection and final inventory

| Component | Selected item / configuration | Selection and current status |
|---|---|---|
| MCU | ESP32-S3 DevKitC-1 N16R8 | 16 MB flash, 8 MB octal PSRAM; purchased; Arduino ESP32 core 3.3.0 build target |
| Main computer | Raspberry Pi 5 | Perception / Control host; USB serial reception reported successful |
| IMU | MPU-6050 breakout | I²C, data-ready interrupt, accelerometer and gyroscope; acquired data on bench |
| Speed / direction | Motor-mounted MT6701, I²C module | 14-bit absolute angle; signed count changes; latest communication reliability remains unresolved |
| ESC | THW-1060-RTR | Label: 2-3S LiPo, 5-9-cell NiMH, SBEC 6 V / 3 A; owner-selected F/B/R mode |
| Motor | Tamiya Torque Tuned 54358 | Brushed DC motor; ESC supplies the traction current |
| Steering | Carson metal-gear CS 6 Reflex racing servo | External 6 V supply used in static bench work; precise manufacturer variant not confirmed |
| Chassis / drive | Tamiya TT-02, original gearing | Owner confirms original gears; nominal 8.27 motor revolutions per wheel revolution |
| Tyres | 65 mm diameter | Actual supplied diameter; loaded rolling circumference still to be checked |
| Battery | 2S, 5200 mAh LiPo | Purchased pack; nominal 7.4 V; full-charge voltage reported as 8.4 V |
| Additional Pi loads | Camera Module v2, active cooling, LiDAR | Camera and cooling identified; exact LiDAR model and power requirement unconfirmed |

The early A3144E Hall sensor and TCRT5000 optical module were considered for shaft speed. A single target with a short fixed window gives coarse low-speed resolution and no independent direction measurement. The motor-mounted absolute magnetic encoder became the working implementation. This supersedes earlier low-count shaft-target proposals; those proposals must not be used as current scale values.

The ESC is identified by its actual THW label. Specifications from another manufacturer's similarly named 1060 are not treated as proof for this unit. The servo's exact variant must also be established before treating a catalogue speed as an actuator-model measurement.

## 4. System architecture

The design has three main paths: traction power, regulated electronics power and timestamped control/data. The battery supplies the ESC traction input and separate regulator branches. The ESP32 is powered through its supported low-voltage input or USB supply, never from the ESC's 6 V BEC red lead directly. Sensor logic is 3.3 V. Grounds are common for non-isolated signal references; motor current returns through the power harness.

![Functional architecture](figures/system_architecture.png)

The MPU-6050 and encoder use separate ESP I²C controllers in the original V11 arrangement. IMU data-ready edges identify sample time. Encoder angle reads build signed segments and windows. A report snapshot combines current data and source times without pretending all measurements were taken at exactly the same instant.

The host receives a mixed binary stream. It checks framing/CRC, establishes boot identity, pairs data with timing frames, and then records or publishes accepted data. JSON/JSONL is a host-side recording format, not the ESP wire format. The laptop test client and Pi bridge must never own the same serial port at the same time.

Acceleration and steering commands are independent: changing steering preserves acceleration intent. The low-level acceleration controller adjusts the ESC pulse using encoder feedback and its speed reference. Steering is an equivalent road-wheel command mapped to a servo pulse. There is no physical steering feedback sensor.

## 5. Mechanical arrangement and mounting

The lower deck retains the motor, drivetrain, ESC and battery. High-current traction wiring stays short and outside the carrier PCB. The upper deck was proposed as a printed structure spanning the axle region, carrying the Pi, ESP/carrier and supporting electronics. Its usable outline, hole positions, cooling clearance and cable strain relief are not yet a measured mechanical release.

| Item | Placement rule | Remaining confirmation |
|---|---|---|
| MPU-6050 | Rigid mount with known axes; avoid a flexing plate and motor vibration source | Installed x-forward / y-left / z-up transform and position |
| MT6701 | Magnet centred on the motor shaft; stable gap and alignment | Magnet specification, runout, retention and reliable reads at speed |
| Pi / fan | Supported mounting with airflow and USB clearance | Final cooling and mechanical envelope |
| Power converters | Accessible, insulated and ventilated | Temperature at actual full load and regulator specification |
| Harness | Separate signal bundles from motor leads; secure connectors | Final cable lengths, strain relief and continuity |

A component can be above the IMU if it does not load or flex its mount, obstruct service, cause impact or significantly increase vibration. Mounting orientation must be recorded after assembly. The positions of both axles, IMU and LiDAR must use one common vehicle reference for Perception. A PCB design rule check does not establish any of these physical properties.

## 6. Power design and protection status

The purchased pack has nominal stored energy of 7.4 V × 5.2 Ah = **38.48 Wh**. A 30-minute run would require total average battery current no greater than 10.4 A if every rated ampere-hour were usable. With an illustrative 80% usable capacity allowance, that budget becomes 8.32 A, or about 61.6 W at nominal voltage. This is a planning budget, not a measured runtime result. Motor peaks, load, conversion losses, cutoff and battery condition determine real endurance.

The original 7-9 Ah proposal was a sizing assumption. It must not be reported as the installed pack. No measured full-system energy log currently proves the 30-minute target for the 5.2 Ah battery.

### 6.1 Component power budget

The following is an explicit planning model. Except for the battery voltage/capacity and ESC BEC label, these are estimated allowances or device reference values, not measured whole-car electrical loads. Electrical consumption is distinguished from mechanical motor output; the latter cannot be calculated from PWM or speed alone without torque and efficiency measurements.

| Load | Planning operating point | Electrical power | Basis / limitation |
|---|---|---|---|
| Pi 5 compute board | 5 V × 2.0 A average allowance | 10.0 W | Assumption for runtime; workload-dependent, not a measured value |
| Camera Module v2 | 1.5 W allowance | 1.5 W | Planning allocation, not a manufacturer maximum |
| Pi active cooling | 5 V × 0.10 A allowance | 0.5 W | Planning allocation; actual fan label/operating current to be checked |
| LiDAR / adapter | 5 V × 1.0 A provisional allowance | 5.0 W | Exact model unknown; this must be replaced by its actual requirements |
| ESP32-S3 development board | 5 V × 0.20 A allowance | 1.0 W | Board allowance excluding the separately listed sensors; radio/load peaks differ |
| MPU-6050 chip | 3.3 V × 3.9 mA reference | 0.0129 W | Datasheet typical chip current; breakout LED/regulator losses are additional |
| MT6701 chip | 3.3 V × 10 mA reference | 0.0330 W | Datasheet typical; chip maximum 14 mA, module/pull-up losses additional |
| Servo average | 6 V × 0.50 A allowance | 3.0 W | Steering duty/load estimate; actual stall current unmeasured |
| ESC + motor traction | Average battery-side current scenarios: 4 / 7 / 10 A | 29.6 / 51.8 / 74.0 W at 7.4 V | Includes ESC loss in this scenario definition; actual average and peaks unmeasured |

The chip reference currents come from the [MPU-6050 manufacturer specification](https://invensense.tdk.com/wp-www.invensense.com/wp-content/uploads/2015/02/MPU-6000-Datasheet1.pdf) and [MT6701 manufacturer specification](https://www.magntek.com.cn/upload/pdf/202407/MT6701_Rev.1.8.pdf). They are not full module current measurements.

The planned non-servo electronics total is approximately **18.05 W**, equivalent to 3.61 A at 5 V before the small sensor-rail conversion details. The servo adds an estimated 3.0 W average. Assuming 90% conversion efficiency for this planning exercise, the battery supplies `(18.05 + 3.0) / 0.90 = 23.38 W`, or **3.16 A at 7.4 V**, for electronics and steering. The sensors are listed individually to show their contribution; the same USB-powered device must not be counted a second time inside a measured Pi input total.

For regulator selection, use peak requirements rather than this average budget. Allocate a qualified 5 V / 5 A Pi/electronics supply envelope of 25 W only if the combined Pi and attached loads actually fit it. The stated BEC 6 V / 3 A is 18 W of rated output capacity; it is not a measurement of servo consumption or proof that it can meet the unknown servo stall demand. At 90% efficiency, 25 W output needs about 4.69 A from an illustrative 6.0 V input; an 18 W servo branch needs about 3.33 A at the same input. Actual regulator efficiency, thermal limits and usable 2S input range must be checked separately.

### 6.2 Runtime calculation for the purchased battery

Use `E_nominal = V_nominal × capacity_Ah`, `P_battery = P_traction + P_regulated_outputs / efficiency`, and `runtime_minutes = 60 × usable_fraction × capacity_Ah / average_battery_current`. The 80% usable fraction is a conservative planning allowance, not a prescribed discharge cutoff. Cell-voltage monitoring and the actual pack's limits determine the stop point; nominal 7.4 V simplifies a discharge whose voltage changes over time.

| Traction average at battery | Electronics + servo allowance | Total battery current | Total nominal battery power | Runtime, 80% of 5200 mAh | Capacity for 30 min at 80% usable |
|---|---|---|---|---|---|
| 4.0 A | 3.16 A | 7.16 A | 52.98 W | 34.9 min | 4.48 Ah |
| 7.0 A | 3.16 A | 10.16 A | 75.18 W | 24.6 min | 6.35 Ah |
| 10.0 A | 3.16 A | 13.16 A | 97.38 W | 19.0 min | 8.23 Ah |

With this electronics allowance, **30 minutes from 5200 mAh requires traction to average no more than approximately 5.16 A** at nominal battery voltage. This explains why the earlier 7-9 Ah proposal offered more runtime margin. The purchased pack can be used for testing, but a guaranteed 30-minute specification cannot be claimed from its label. The exact LiDAR load, Pi workload, steering load and measured traction current can materially change these results.

### 6.3 Harness current, wire thickness and voltage drop

The table below is a preliminary copper harness schedule for short RC-car runs. Currents are design/check points, not measured draw or certified cable ampacity. Use flexible stranded copper, not copper-clad aluminium. The positive and return conductors of each power branch need the same current capability. Connector contacts, crimps, insulation temperature, bundling, ambient heat and fuse coordination can be the limiting element.

For the illustrative voltage-drop calculation at 20 °C, use copper resistivity `ρ = 0.01724 Ω·mm²/m`, `R_loop = 2 × one_way_length × ρ / area`, `ΔV = I × R_loop`, and `wire_loss = I² × R_loop`. Contact/fuse/switch resistance is additional. Use the actual supplied cable resistance and hotter operating temperature when releasing the harness; the figures below are ideal copper calculations.

| Branch | Current check point | Proposed wire | Copper area | Assumed one-way length | Calculated loop drop / loss |
|---|---|---|---|---|---|
| Battery to traction distribution / ESC | 20 A illustrative check; actual peaks unknown | 12 AWG, or retain a larger original lead | 3.31 mm² | 0.30 m | 0.063 V / 1.25 W |
| ESC to motor | 20 A RMS illustration; actual PWM phase current unknown | Retain original motor leads; 14 AWG example, never downsize blindly | 2.08 mm² | 0.20 m | 0.066 V / 1.33 W |
| Battery to 5 V regulator | 6 A planning check | 18 AWG | 0.823 mm² | 0.30 m | 0.075 V / 0.45 W |
| 5 V regulator to Pi input | 5 A supply envelope | 16 AWG power pair / appropriately rated complete cable | 1.31 mm² | 0.30 m | 0.040 V / 0.20 W |
| 6 V supply to servo | 3 A BEC-rating check; servo stall still unknown | 20 AWG extension or heavier compatible lead | 0.518 mm² | 0.30 m | 0.060 V / 0.18 W |
| 5 V branch to ESP | 0.5 A allocation | 24 AWG | 0.205 mm² | 0.20 m | 0.017 V / 0.008 W |
| Sensor supply/ground, each module | 20 mA allocation | 26 AWG | 0.129 mm² | 0.20 m | 0.0011 V / 0.00002 W |
| I²C, interrupt and PWM logic | Signal current, not motor/servo supply | 24-26 AWG | 0.205-0.129 mm² | Keep short, initially about 0.20 m | Qualify edge timing/noise; DC drop is not the main constraint |

AWG refers to conductor area, not the outside diameter of the insulation. For reference, 12/14/16/18/20/24/26 AWG have approximate bare equivalent copper diameters 2.05/1.63/1.29/1.02/0.81/0.51/0.41 mm. Stranded construction and insulation make the finished cable thicker. The areas follow the AWG geometric definition; this table is not an ampacity certification.

At the 5 A Pi check point, the ideal 16 AWG pair loses only about 40 mV over the assumed 0.30 m one-way run. Actual voltage must still be checked at the Pi while loaded, including all connectors. A good wire pair does not provide USB-C current negotiation or overvoltage protection. Ordinary loose jumper contacts must not carry the Pi's full supply current. A higher-voltage USB-PD profile must never be applied to a Pi 5 that expects its 5 V supply. [Pi 5 USB power application note](https://pip-assets.raspberrypi.com/categories/685-app-notes-guides-whitepapers/documents/RP-009856-WP-1-USB%20Power%20delivery%20on%20Raspberry%20Pi%205.pdf)

The selected XH connectors carry sensor power or logic on the carrier. Genuine XH is specified at 3 A with AWG22 under the manufacturer's conditions; this is not a 5 A Pi or traction connector. Clone contact quality must be checked. J3 carries only two control signals; servo/ESC power and its return use their own harness. J6 is a ground connection, not permission to route motor return current through carrier copper. [JST XH specification](https://www.jst-mfg.com/product/pdf/eng/eXH.pdf)

Fuse values and the main disconnect remain **unselected** until the real startup/stall/transient currents and the lowest-rated harness element are known. Use a DC-rated fuse/holder near the battery positive and branch protection where conductor size changes; coordinate the fuse curve, wire heating and fault clearing. The pictured AC-rated rocker switch has no confirmed traction DC rating. Do not treat its AC marking or a continuity test as approval for interrupting the battery/motor current. The battery's C-rating is a source-current claim, not a current limiter protecting thin wires.

### 6.4 Measurements required to close the power design

Record total battery current and voltage with all peripherals running, regulator input/output current and voltage, Pi input voltage, servo steering peaks, traction startup/steady current and harness/regulator temperatures. An ordinary multimeter current socket must not be inserted into an unknown high-current traction circuit; use a suitably rated inline RC wattmeter or DC current clamp. Keep the pack's balance/cell monitoring and low-voltage policy within its supplier's limits.

Replace each provisional load and length in the budget with that evidence. Recalculate runtime from integrated battery energy or average current over representative driving, then select the final fuse, connector and wire ratings using their actual manufacturer data. This sequence turns the planning schedule into a released electrical design without representing estimates as fault-free measured readings.

| Branch | Intended path | Release status |
|---|---|---|
| Traction | Battery → suitable fuse / rated disconnect → ESC → motor | Electrical harness and current-dependent fuse choice need confirmation |
| Servo | Verified 6 V regulator or confirmed ESC BEC → servo power | Bench supply measured at 6 V; final branch and transient margin to be recorded |
| ESP32 | USB or qualified 5 V input, then board 3.3 V regulator | Avoid multiple unreviewed 5 V sources/backfeed; 6 V BEC is not a 5 V input |
| Sensors | ESP 3.3 V and common ground | Confirm current, decoupling, pull-ups and cable integrity |
| Pi and peripherals | 2S battery → qualified 5 V regulator → suitable power cable → Pi | Exact regulator/protection/cable not qualified; owner currently proposes a fuse |

The Pi 5 official supply specification is 5 V / 5 A. Its power input must remain within the supported voltage range under startup and load. Ordinary male/female jumper leads are not a qualified high-current Pi power harness. A regulator's advertised peak current does not prove its continuous output, cooling, dropout or transient behavior. [Raspberry Pi power documentation](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html#power-supply)

A fuse protects against excessive current when correctly coordinated with wiring and fault current. It does not clamp overvoltage. Earlier DPS5015 and crowbar drawings were design proposals, not evidence of installed overvoltage protection. An SCR crowbar, if used, must be coordinated with the fuse, trip tolerance, source current and wiring; an unqualified crowbar can fail to clear or trip spuriously. This report does not release the earlier power proposal as a tested Pi supply.

Motor suppression and supply decoupling were reviewed during wiring discussions. An ESC input capacitor supports its DC input bus and does not automatically prove suppression at the brushed motor terminals. Final suppression components, polarity, placement and ratings must be inspected on the installed assembly. The R6 carrier intentionally retains only the two selected resistor positions and ground terminal; it is not a power-protection board.

## 7. Electrical wiring and pin maps

**Use one complete map.** Original V11 is the default firmware delivered in this release. Opposite-header and R6 carrier routing are separate variants. All sensor grounds must reference ESP ground. Do not use GPIO19. Espressif's GPIO/board documentation is the hardware reference; pin availability depends on the module and board revision. [ESP32-S3 DevKitC-1 guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.1.html)

| Signal | Original V11 - active default | Opposite-header variant | R6 carrier variant |
|---|---|---|---|
| Encoder SDA | GPIO10 | GPIO1 | GPIO5 |
| Encoder SCL | GPIO11 | GPIO2 | GPIO4 |
| MPU SDA | GPIO8 | GPIO39 | GPIO15 |
| MPU SCL | GPIO9 | GPIO40 | GPIO16 |
| MPU INT | GPIO7 | GPIO21 | GPIO17 |
| ESC signal | GPIO4 | GPIO41 | GPIO7 |
| Servo signal | GPIO5 | GPIO42 | GPIO6 |

| Device terminal | Connect to, for original V11 | Notes |
|---|---|---|
| MT6701 VDD / 3.3 | ESP 3V3 | Module supply must match its actual specification |
| MT6701 GND | ESP GND | Common signal reference |
| MT6701 SDA / SCL | GPIO10 / GPIO11 | I²C bus; pull-ups to 3.3 V, not 5 V |
| MT6701 ANALOG/PWM | Not connected | Combined alternative output is unused |
| MPU VCC / GND | ESP 3V3 / GND | Breakout and chip supply are not interchangeable assumptions |
| MPU SDA / SCL / INT | GPIO8 / GPIO9 / GPIO7 | Separate I²C controller and data-ready line |
| MPU AD0 | GND | Selects address 0x68; not an actively driven GPIO |
| MPU XDA / XCL | Not connected | Auxiliary sensor bus unused |
| ESC signal / signal GND | GPIO4 / common GND | Main ESC battery input is a separate high-current path |
| ESC BEC red lead | Insulated if unused | 6 V; never connect directly to ESP 3V3 or 5 V |
| Servo signal / power / GND | GPIO5 / verified 6 V / common GND | Servo current must not pass through an ESP GPIO |
| ESP COM/UART USB socket | Laptop or Pi USB | 921600 baud, 8N1 for binary integration |

I²C needs pull-ups because its signal lines are open drain. The encoder board was reported to have 4.7 kΩ pull-ups. Additional 4.7 kΩ parts in parallel would produce about 2.35 kΩ; they are not automatically required. Verify the actual board population before fitting the carrier's optional positions. Idle SDA/SCL at 3.3 V does not establish that a device acknowledges or that transactions are reliable.

Separate actuator power is expected during sensor-only tests. An unplugged servo/ESC does not by itself invalidate a disarmed IMU/encoder reading. Conversely, no sensor ACK or a stale speed must not be treated as a valid stationary zero. The red BEC power lead and the signal ground have different roles; a shared signal ground is required even when the red lead is not used.

## 8. Carrier PCB development

The PCB work progressed from a broader power/interface concept to a compact, single-sided carrier for the existing ESP board and sensor/actuator connectors. The selected R6 keeps the two encoder resistor positions and adds a KF128-5.0-2P ground terminal. Earlier extra-capacitor/resistor revisions remain design history and are not described as populated parts.

| Property | R6 design value |
|---|---|
| Outline | 68 × 63 mm; within the earlier 77 × 63 mm maximum |
| Copper | Single B.Cu layer; zero vias and zero wire jumpers |
| Routing | Nominal 0.4 mm tracks; 0.2 mm clearance |
| Mounting | Four 2.2 mm non-plated M2 holes, centres 3 mm from edges; 62 × 57 mm rectangle |
| ESP sockets | Two 1×22 headers, 2.54 mm pin pitch; 25.4 mm row spacing |
| J1 encoder power | 2-pin XH: pin 1 = 3V3; pin 2 = GND |
| J5 encoder bus | 2-pin XH: pin 1 = SCL / GPIO4; pin 2 = SDA / GPIO5 |
| J2 IMU | 4-pin XH: 1 = 3V3; 2 = GND; 3 = SCL / GPIO16; 4 = SDA / GPIO15 |
| J3 actuator signals | 2-pin XH: 1 = servo / GPIO6; 2 = ESC / GPIO7; signals only |
| J4 IMU extra | 2-pin XH: 1 = INT / GPIO17; 2 = AD0 / GND |
| J6 ground terminal | KF128-5.0-2P: both pins = GND; 5.0 mm pitch |
| R1 / R2 | Optional 4.7 kΩ encoder pull-ups; 10.16 mm lead spacing |

The XH footprints copied from the supplied reference use **2.50 mm pitch**, although earlier requests called them 2.54 mm. The 2-pin body is 7.40 × 5.75 mm with 1.0 mm drill; the 4-pin body is 12.40 × 5.75 mm with 0.95 mm drill. The ground terminal footprint has a 1.4 mm drill and 10 × 10.5 mm body. Physical connector fit still requires confirmation against the purchased parts.

The saved R6 verification reports zero ERC violations, zero DRC violations, zero unconnected items and zero schematic parity issues. These are CAD checks. The board has not been established as manufactured, assembled, powered or fitted to the final deck. Manufacturing files and editable KiCad sources are in `hardware/carrier-R6`. Do not use original V11 pins on this carrier without changing the firmware map to R6.

## 9. Software development and repository structure

Firmware evolved from standalone sensor/PWM checks into integrated telemetry, robust timestamping, host recording and acceleration control. The design retains separate modes so that a bench test's behavior is not silently substituted for an integration mode.

| Area | Main files | Purpose |
|---|---|---|
| Original manual V11 | `firmware/laptop_manual/` | Requested laptop-operated controller; original archive restored byte for byte |
| Integrated profile 9 | `firmware/integrated_car/` | Receipt/deadline-aware integrated controller; distinct policy from V11 |
| Acquisition / vehicle prototype | Other firmware profiles | IMU, encoder, telemetry and calibrated-output gating reference implementations |
| Binary formats | `protocol.py`, `control_link.py`, C++ packet headers | Encoding, CRC, mixed-stream parsing and command/status handling |
| Laptop commands | `integrated_console.py`, `integrated_link.py`, `laptop_session.py` | Independent serial worker, acceleration/steering commands, readable display and recording |
| Pi decoder test | `pi_decoder_test.py` | Receive-only verification of frames, boot identity, pairing and diagnostics |
| Verification | `test_*.py`, `tests/test_*.cpp`, `tools/validate_software.py` | Host/model regressions and cross-language protocol checks |
| Firmware build | `tools/build_firmware.py` | Explicit, pinned build options for ten configurations |

The original V11 archive SHA-256 and hashes for each firmware file are recorded in `evidence/2026-12-24/original_v11_source_manifest.json`. Original means the restored firmware bytes, not merely a renamed later sketch. Host tools and report/evidence additions are separately updated. Profile numbers stored in recordings identify what actually ran.

The low-frequency terminal display makes speed, acceleration and IMU values readable while the serial stream continues at its configured rate. The background worker prevents typing or waiting for keyboard input from blocking serial service. Recording preserves structured data for offline checking; visual observation alone cannot establish timing or a controller's tracking error.

## 10. Sensor implementation

### 10.1 MPU-6050 acquisition

| Parameter | Implemented value / meaning |
|---|---|
| Address | 0x68 with AD0 grounded; WHO_AM_I expected 0x68 |
| Acceleration full scale | ±4 g; ACCEL_CONFIG = 0x08; 8192 counts/g |
| Gyroscope full scale | ±1000 °/s; GYRO_CONFIG = 0x10; 32.8 counts/(°/s) |
| Low-pass setting | CONFIG = 3: nominal gyro 42 Hz, acceleration 44 Hz |
| Divider | SMPLRT_DIV = 0; nominal 1 kHz internal output in this mode |
| Published report profile | 100 Hz latest-sample telemetry, not lossless delivery of every 1 kHz sample |
| Timestamp | Data-ready acquisition time; separate report snapshot time |
| Units | Acceleration m/s²; angular velocity rad/s |
| Calibration applied | No gyro bias subtraction or accelerometer bias/scale correction; gravity retained |

Conversion is `accel = counts × 9.80665 / 8192` and `gyro = counts × π / (180 × 32.8)`. Perception's request for raw values is interpreted as raw scaled physical measurements, without attitude/gravity removal or embedded bias correction. It does not require transmitting integer ADC counts instead of SI units in the agreed core frame.

The driver has explicit retry, reset-wait, wake-wait, configure and ready states, non-blocking setup, register checks and recovery. Source time must advance to identify a new sample. A successful I²C transaction, a valid flag and confirmed vehicle-axis alignment are distinct requirements. Installed axes are not currently signed off; `axes_confirmed` remains false in the reviewed recordings.

### 10.2 MT6701 and speed calculation

The motor encoder provides 16,384 counts per revolution. Signed angle unwrapping determines direction; configured sign is -1 for the current implementation and must be confirmed after final installation. With nominal TT-02 ratio 8.27, the effective count scale is 16,384 × 8.27 = **135,495.68 counts per nominal wheel revolution**. This is a converted scale, not a physical integer tooth count on a wheel sensor.

For a valid interval, wheel-equivalent speed is `v = (Δcounts / 16384) × (π × 0.065 / 8.27) / Δt`. Motor RPM is `60 × Δcounts / (16384 × Δt)`. Multiply m/s by 3.6 for km/h. The Pi must not divide the already converted speed by the gearing again. Tyre deformation, slip, drivetrain differential behavior and actual loaded circumference affect its relationship to ground speed.

The acquisition task uses a 400 kHz bus, nominal 400 µs polling and a 1000 µs maximum gap for an unambiguous signed segment. Short contiguous intervals feed a roughly 100 ms speed window. Coverage must be at least 80%, with an accepted window no longer than 150 ms. Gaps are reported; the controller must not fabricate missing revolutions or advance the source time for a reused value. Core wheel reporting remains nominally every 10 ms.

Continuous telemetry at standstill is implemented: a healthy, newly latched zero-count window represents valid zero speed. Missing reads and invalid intervals represent unavailable speed. Latest hardware communication faults are unresolved; replacing a sensor did not by itself establish the cause. Hardware investigation is paused while this documentation is completed. [MT6701 manufacturer datasheet](https://www.magntek.com.cn/upload/pdf/202407/MT6701_Rev.1.8.pdf)

## 11. Actuator control and measured static mapping

### 11.1 Steering

The actual wheel measurements below were supplied and accepted by the project owner. Positive equivalent angle means left steering. These are static points, not a measured dynamic transfer function.

| Servo pulse | Left front wheel | Right front wheel | Equivalent mean command |
|---|---|---|---|
| 1250 µs | +20° left | +18° left | +19° / +0.331613 rad |
| 1500 µs | 0° | 0° | 0 rad |
| 1750 µs | -18° right | -20° right | -19° / -0.331613 rad |

The individual maximum observed wheel angle is 20° = 0.349066 rad. The controller uses the equivalent mean limit of 19°, not an instruction to command both front wheels to 20°. Approximate pulse conversion is `pulse_us = 1500 - 753.9 × delta_rad` over the accepted range. Intermediate angles are interpolated; no full multipoint linkage calibration is claimed.

The servo shaft angle was reported as 25° at the limits. Whether that was centre-to-end or total travel was not conclusively recorded, so it is not used to derive a measured servo ratio. V11's configured steering slew is 1.0 rad/s, a software choice. Mechanical delay, rate under load, backlash, hysteresis and PWM-to-motion latency remain unmeasured.

### 11.2 Motor / ESC and acceleration conversion

Actual raised-wheel commissioning observations establish neutral at 1500 µs, forward motion above neutral, inconsistent startup around 1563-1564 µs and reported repeatability at approximately 1565 µs (5 of 5 attempts). Smooth speed increase was observed with increased forward pulse. The final controller signal envelope is 1000-2000 µs; it is not restricted to the earlier test ceiling of 1650 µs. These signal endpoints are not verified loaded current, torque or braking limits.

Acceleration is not sent directly to the brushed motor. Embedded integrates requested acceleration into a speed reference, compares measured speed/acceleration with that reference, and adjusts an ESC pulse using feedback and provisional feedforward. `A 0` holds the current speed reference while moving; near zero it represents stationary operation. The reference is capped at 25 km/h forward and 10 km/h reverse. The V11 command input range is ±0.5 m/s².

Encoder speed is averaged; the displayed and controller acceleration values are fitted derivatives of speed over finite windows. They are delayed, smoothed estimates, not independent IMU body acceleration. Their agreement with a request at selected times does not establish tracking under every load. A speed-reference cap can reduce actual acceleration toward zero even while the requested positive acceleration remains visible.

The ESC is in F/B/R mode. Negative acceleration while moving forward requests deceleration to zero; the controller does not interpret a held braking request as an automatic reverse request. Reverse entry requires a new explicit command after stable zero and approximately 2 s of neutral. Positive acceleration while reversing reduces the reverse speed. These semantics must be retained in the final command interface and checked on the actual loaded car.

## 12. Operating modes and fault handling

| Behavior | Original manual V11 / profile 11 | Integrated profile 9 |
|---|---|---|
| Intended use | Explicit laptop stand testing | Integration candidate with Pi/host receipts |
| Pi receipt requirement | Disabled | Complete-pair acknowledgement required |
| Command expiry enforcement | Disabled in manual mode | Enforced under its command/session rules |
| Missing sensor/feedback | Warning, hold last PWM; reference update can pause | Fault handling can neutral/disarm |
| Manual STOP | Neutral/disarm; suppress servo pulses | Explicit stop/revoke supported |
| QUIT / lost laptop port | Does not intentionally send STOP | Governed by integrated receipt/deadline policy |
| Autonomous release | Not approved | Requires joint policy and physical validation |

Manual V11 implements the owner's explicitly requested manual-STOP-only bench behavior. It does not automatically disarm for missing receipts, command timeout, missing encoder/IMU, no motion, wrong direction or brake-response failure. If feedback is missing, it can retain the previous actuator output. A lost terminal with the ESP still powered therefore does not guarantee a stop. The normal speed reference caps cannot guarantee physical speed with unusable feedback.

`STOP` requests neutral; it does not disconnect battery power and does not prove active braking or immediate physical rest. A board reset or power failure can also interrupt output physically. Neither is a tested emergency strategy for autonomous operation. Keep the manual mode explicitly named in the repository and handoff.

The separate integrated receipt policy trips after the fourth outstanding complete data/timing pair, or a configured transmit stall. At 100 Hz the separate stall guard is nominally 40 ms. A receipt restores link health, but motion requires a fresh authority context and explicit rearming in that mode. This earlier design is not enabled by the restored manual V11 baseline. The final operational choice must be jointly accepted rather than inferred from either a laptop test or the state contract.

## 13. Pi communication and agreed interfaces

The serial transport is 921600 baud, 8N1, binary, little-endian integers and IEEE-754 float32 through the ESP USB-to-UART COM socket. USB read boundaries can split or combine frames. A receiver buffers arbitrary chunks and checks frame type, version, length and CRC.

| Direction / frame | Type | Length | Nominal use |
|---|---|---|---|
| ESP → host sensor data | 0x01 v1 | 54 bytes | 100 Hz |
| ESP → host source timing | 0x03 v1 | 42 bytes | One companion per data frame, same sequence |
| ESP → host clock sync | 0x02 v1 | 14 bytes | 1 Hz cross-check |
| ESP → host status | 0x11 v1 | 64 bytes | 10 Hz and command responses |
| ESP → host diagnostics | 0x14 v1 | 128 bytes | Optional 10 Hz; includes controller/profile evidence |
| Host → ESP command | 0x10 v1 | 64 bytes | Session/action, steering and acceleration |
| Host → ESP receipt | 0x12 v1 | 20 bytes | Integrated receipt mode; not required by manual V11 |

All frames start `A5 5A`. CRC-16/CCITT-FALSE uses polynomial 0x1021, initial 0xFFFF, no reflection and XOR-out 0. CRC excludes the two marker bytes and the CRC itself. Coverage is bytes 2-51 for data, 2-39 for timing and 2-11 for sync. The stored CRC is little-endian; the check string `123456789` gives 0x29B1. This is a transmission integrity check, not authentication.

Perception accepted the 01/03 pairing by sequence within a confirmed boot. Orphans and mismatches are discarded and counted. Boot identity comes from status; sequence wrap from 65535 to 0 is normal if time moves forward. A new boot nonce or backwards 64-bit report time signals a restart. A valid zero-speed message continues at standstill. Invalid, stale and duplicate sensor samples are not published as valid zeros.

Source times are the type-03 IMU data-ready time and wheel count-latch endpoint. Report time is the ESP snapshot. Receipt time is the Pi arrival. Perception maps source time into ROS time; it applies the half-window wheel correction itself, approximately 5 ms for a 10 ms window. The ESP does not apply that correction. Steering time is the last successful servo API write, not measured mechanical response. The legacy 32-bit IMU timestamp and 16-bit ages are not authoritative when type-03 is present.

| Perception agreement | Agreed behavior / open boundary |
|---|---|
| Initial rate | 100 Hz; revisit 200 Hz after CPU/jitter measurements |
| Port owner | One `apex_esp_bridge` process; planned udev name `/dev/apex_esp` |
| IMU ROS topic | `/imu/data`, `sensor_msgs/Imu`, rad/s and m/s²; bias and gravity retained |
| Vehicle ROS topic | `/vehicle/measured`, `ackermann_msgs/AckermannDriveStamped`; speed and commanded road-wheel angle |
| ROS timestamps | Mapped source acquisition time, not serial arrival time |
| Wheel freshness | Source latch must advance; stale after 50 ms, LOST after 1 s without fresh valid wheel data |
| IMU loss | 50 ms LOST threshold in the agreed state behavior |
| Clock mapping | Sliding minimum-delay report-time fit, 1 Hz sync cross-check; one-way delay still needs physical validation |
| Control sharing | Relay commands/status through sole port owner; final ROS topics/types/QoS/reconnect still joint work |

The v0.4 state contract describes Perception-to-Control state and recovery, including the IMU gap treatment. Its flag values are not the ESP validity mask. `imu_gap_predict` remains off on the car pending real timing evaluation. Proposed schema 1.2 age fields and state recovery implementation remain a joint integration item; this report does not claim the Pi repositories implement them merely because embedded timestamps exist.

## 14. Testing and calibration work

Testing checks that a component or behavior works and detects failures. Calibration estimates the conversion or response parameters needed for quantitative use. A sensor ACK, plausible numbers and a direction check are useful tests; they do not establish absolute scale, installed axes or long-term reliability. Static steering measurements establish endpoints but do not measure actuator delay.

| Work item | Evidence / result | Completion boundary |
|---|---|---|
| MCU upload and serial | Repeated successful sketch/host use | Software communication established; no new hardware test in this report update |
| IMU identity / acquisition | WHO_AM_I, data-ready observations, raw CSV | Functional acquisition demonstrated; final wiring reliability and installed axes open |
| Stationary IMU | Two strict clean pre-recovery subsets | Bias/noise observation; corrections not applied |
| IMU direction | Accepted provisionally by owner | Final installed transform still required |
| Six-face calibration | Procedure and provisional estimates prepared | Vibration/fixture quality not validated; not a released calibration |
| Encoder detection / rotation | Earlier ACK, angle and signed running observations | Current NACK issue unresolved; no whole-system hardware pass |
| Steering static | Three PWM points, two front-wheel angles each | Accepted static endpoint mapping |
| Steering dynamics | Logging procedure prepared | Delay/rate/load characterization pending |
| ESC commissioning | Neutral, forward threshold and smooth response observations | Initial raised-wheel behavior demonstrated |
| Automatic PWM sweep | 1570-1650 µs, 10 µs increments; 10 s drive / 5 s neutral procedure and captures | Whole-trial summaries not used as fault-free calibration |
| Acceleration / reverse | Actual clean profile-9/10 moving records | Observations retained; V11 loaded tracking not demonstrated |
| Pi decoder | Offline fixtures/tests and owner-reported live reception | Full live run evidence/version/OS record still needed |

The clean-reading selection is explicit and repeatable. It requires no active fault, ready/fresh IMU, finite speed, advancing source time, acceptable age and coverage, zero cumulative I²C/IMU/parser/TX errors, and a one-second quiet period after startup, warnings or counter changes. Historical timing-gap totals are preserved and can be nonzero before a selected interval. A new gap excludes its immediate interval and restarts the quiet period. Thus the report shows clean selected readings without claiming that an entire source run was fault free.

The separate IMU filter requires ready/fault-free/present/valid data, completed startup settling, generation 1, no recovery or error counters, source age no greater than 5 ms and strictly advancing source times. Only pre-recovery intervals are retained. Excluded data are not replaced with zero or interpolation. Source filenames and SHA-256 hashes are stored with the evidence.

## 15. Fault-free actual measurements

### 15.1 Retained recording inventory

| Recorded firmware profile | Selected diagnostic readings | Selected moving readings |
|---|---|---|
| 9 | 212 | 116 |
| 10 | 6,858 | 4,527 |
| 11 | 92 | 0 |
| Total | 7,162 | 4,643 |

Moving is defined here as armed and absolute encoder speed above 0.05 m/s. This is a data-selection definition, not a vehicle standstill threshold or ground-speed certification. Profile-10 data must not be relabelled as V11. The latest V11 evidence establishes selected stationary communication only.

![Selected clean running evidence](figures/profile10_clean_running.png)

The figure shows actual selected profile-10 readings from `integrated_20261208_202227_284893.jsonl`. Lines are broken at source/boot/segment boundaries. The measured acceleration is a filtered encoder derivative. Raised-wheel versus loaded-road condition was not consistently stored in these integrated recordings, so the plot is not presented as a ground-loaded validation.

| Example (profile 10) | n | Mean m/s | Mean km/h | a request / estimate (m/s²) | Mean PWM (µs) |
|---|---|---|---|---|---|
| Forward tracking | 19 | 4.3356 | 15.608 | +0.20 / +0.1882 | 1627.75 |
| Forward deceleration | 19 | 2.7323 | 9.836 | -0.20 / -0.1935 | 1594.45 |
| High-speed steady interval | 20 | 6.6238 | 23.846 | +0.20 / +0.0375 | 1705.14 |
| Reverse example | 20 | -2.3854 | -8.588 | -0.20 / -0.0906 | 1358.31 |

Each example uses the final two seconds ending at the last selected moving reading of the named command/intent. Only qualifying readings are averaged; the evidence summary stores the source and definition. These are examples, not a full settling-time or tracking-error acceptance test. The high-speed interval is near steady speed: its small acceleration despite a positive request is not proof of 0.2 m/s² tracking. The V11 feedforward anchor was derived provisionally from that earlier profile-10 interval.

### 15.2 Clean stationary IMU values

| Axis | Mean | Standard deviation | Unit |
|---|---|---|---|
| ax | +0.802569 | 0.014439 | m/s² |
| ay | -0.575543 | 0.013305 | m/s² |
| az | +10.244958 | 0.019474 | m/s² |
| gx | -0.062909 | 0.000721 | rad/s |
| gy | -0.026672 | 0.000860 | rad/s |
| gz | -0.016083 | 0.000765 | rad/s |

The table uses the second stationary capture's selected pre-recovery interval: **4,016 readings spanning 40.1505 s**. These are raw scaled SI measurements from the actual stationary capture; no bias was removed. The other retained stationary subset contains 2,564 readings over 25.6308 s. Mean acceleration magnitude in the second subset is **10.29247 m/s²**, above nominal gravity. Low noise does not prove correct absolute calibration. Mount tilt, offsets, scale, fixture and installation remain separate questions.

The source CSVs are dated 13 November 2026 and predate the final V11 release. Their statistics are reported as IMU bench evidence, not V11 hardware validation. No faulty rows or post-recovery intervals are included in these measurement tables.

## 16. V11 baseline and software verification

The repository default is `firmware/laptop_manual/laptop_manual.ino`, with all its required headers. It matches the original V11 archive. The original GPIO map is encoder 10/11, MPU 8/9/7, ESC 4 and servo 5. Changing a map for the opposite header or R6 is a different build revision, even if the controller logic remains the same.

| Verification | Result / evidence | What it establishes |
|---|---|---|
| Original baseline identity | Firmware SHA-256 manifest; byte-for-byte match to original archive | Source provenance |
| Current local Python suite | **83 tests PASS**; stored test log | Host protocol, decoding, session, build-profile and evidence-selection regressions |
| Original V11 ESP compile | **PASS** in fresh CI, core 3.3.0; 406,779 flash bytes; 24,396 static RAM bytes | Sketch builds for the selected target; no physical execution claim |
| Host C++ and cross-language checks | **PASS**: six model suites, packet compatibility and Pi receipt round-trip | MPU, vehicle, endpoint, MT6701, integrated and manual models; packet/receipt interoperability |
| ESP build matrix | **PASS**: all ten build configurations | All selected firmware profiles compile with pinned core/options |
| R6 saved CAD checks | ERC 0, DRC 0, unconnected 0, parity 0 | Electrical/layout consistency of the saved design, not physical board approval |

The ten build configurations are original manual V11, integrated profile 9, UART simulation, MPU acquisition, read-only encoder bench, IMU bench, vehicle, vehicle with outputs enabled behind calibration gates, proposed wheel diagnostics v2, and planned 200 Hz vehicle telemetry. Compile success of the optional 200 Hz/v2 variants does not mean operational approval.

C++ tests check state transitions and numerical behavior against test models; host tests also exercise corruption, fragmented frames, duplicate/missing samples, boot identity and receipt behavior. Manual-mode regressions explicitly check persistent output without ACK/refresh, feedback-loss hold, steering continuity, attach behavior and explicit revoke. Tests distinguish this behavior from profile 9 instead of silently applying one policy to both.

The local machine does not provide the C++ compiler used by CI; no fresh local C++ success is inferred from the Python results. Fresh verification completed successfully for software revision `1ff01316b26481da3f7b7d76eafbbdb40bd192db`, [Actions run 51642325900](https://github.com/alyeldeenahmed/APEX-Embedded/actions/runs/51642325900). The permanent receipt is `evidence/2026-12-24/github_ci_result.json`. A later documentation/evidence release preserves the original firmware archive's line endings; the CI source had normalized line endings with the same code. The release workflow checks that published revision independently. The earlier local build used 386,755 flash bytes and 24,404 static RAM bytes; build size is environment-dependent and is not a firmware identity test. Historical 74-test/older CI records remain historical records, not the current result.

## 17. Handoff to Perception and Control

### 17.1 Perception handoff

Delivered material includes the core frame/timing specification, mixed-stream decoder, receive-only Pi test, source-time semantics, signed nominal encoder conversion, continuous standstill reporting, and selected actual captures in CSV form. Raw scaled IMU values retain bias and gravity as requested. The owner reports that the Pi successfully read ESP messages in a completed communication test; a retained live capture and environment record are still required for a reproducible acceptance record.

Perception should use one serial owner, validate boot/pairing/CRC, map source time, suppress invalid/duplicate ROS samples and keep link health separate from sensor freshness. A held number is not a new acquisition. The wire steering value is a command, not measured steering feedback. ROS publication should honor the final validity gates rather than treating available diagnostic numbers as accepted estimator measurements.

Still needed from the shared integration: installed geometry and IMU transform; measured live timing/jitter and clock uncertainty; final validity/direction acceptance; command/status ROS relay details; schema age-field implementation; and a recorded decoder acceptance run. The encoder reliability issue must be resolved before continuous wheel feedback is claimed.

### 17.2 Control / MPC handoff

Embedded provides the static equivalent steering range ±0.331613 rad, neutral/endpoints 1500 / 1250 / 1750 µs, acceleration units m/s², signed wheel speed, 25/10 km/h reference limits and the current bench controller behavior. The 1.0 rad/s steering slew is a software setting. Dynamic actuator delay, loaded steering rate, braking response, achievable longitudinal acceleration and lag remain measurements to be supplied by Embedded/mechanical testing.

Control requested actuator limits and delays and rejected the earlier forward-only/unmeasured-direction proposal. MT6701 signed direction is now implemented, but the installed sign and reliability still require proof. A catalogue servo speed or a model regression is not a substitute for that proof.

Joint decisions remain: command/status ROS relay through Perception's bridge; authority/reconnect/rearm policy; selected operational fault behavior; treatment of unavailable feedback and reverse/rollback; and accepted model parameters/log format. The laptop manual mode must not be introduced into autonomous operation without that explicit agreement.

## 18. Remaining work and release sequence

| Priority | Task | Completion evidence |
|---|---|---|
| 1 | Resolve MT6701 communication on the selected final pin map | Sustained clean ACK/angle/read capture; power/wiring/board checks recorded |
| 2 | Finish permanent harness and confirm IMU axes/mount | Continuity, connector orientation, installed transform and clean stationary/motion capture |
| 3 | Qualify Pi regulator, cable and protection | Exact parts, measured startup/full-load voltage, temperature and transient behavior |
| 4 | Release deck/PCB physical fit | Actual dimensions, mounted clearance, connector fit and assembly inspection |
| 5 | Validate encoder direction/scale and loaded rollout | Signed forward/reverse capture and independent distance/speed reference |
| 6 | Measure loaded steering and motor dynamics | Step logs, delay/rate fit, braking/reverse response and repeatability |
| 7 | Validate acceleration control on ground | Requested vs independently checked response, load/traction/battery conditions and tracking criteria |
| 8 | Agree operational integration policy | One signed interface revision for ROS relay, rearm, communications and emergency behavior |
| 9 | Record live Pi integration acceptance | Matching firmware/hash/map, Pi environment, raw capture, CRC/pair/freshness/jitter summary |
| 10 | Measure whole-system endurance | Battery current/energy log with all peripherals; achieved runtime and cutoff margin |

Proceed from reliable sensing and power to controlled actuator tests, live Pi integration and loaded validation. Preserve V11 as a named bench baseline. Record later GPIO/policy/controller changes and tie every result to its code, configuration and actual conditions.

## Appendix A. Parameter register

| Parameter | Value | Classification |
|---|---|---|
| Battery | 2S, 5200 mAh; 8.4 V full charge | Purchased / owner measurement |
| Gear scale | 8.27:1 nominal; original TT-02 gears | Configuration; loaded scale validation pending |
| Tyre diameter | 0.065 m | Actual supplied measurement; loaded circumference pending |
| Encoder resolution | 16,384 counts/motor revolution | Device / implementation scale |
| Encoder configured sign | -1 | Installation-dependent configuration |
| Encoder bus / target poll | 400 kHz / 400 µs | Software configuration; not a physical timing guarantee |
| Maximum signed-segment gap | 1000 µs | Algorithm limit |
| Controller speed window | About 100 ms; ≥80% coverage; ≤150 ms accepted window | Algorithm configuration |
| Core telemetry | 100 Hz, 96 bytes per paired report | Agreed initial profile / nominal scheduling |
| UART | 921600 baud, 8N1 | Implemented transport |
| MPU ranges | ±4 g; ±1000 °/s | Source configuration |
| DLPF | Gyro 42 Hz; acceleration 44 Hz | Device setting 3 |
| Steering equivalent limit | ±0.33161256 rad | Static mapping from actual wheel points |
| Steering software slew | 1.0 rad/s | Software choice; not measured actuator rate |
| ESC neutral | 1500 µs | Actual bench observation / configured value |
| ESC signal envelope | 1000-2000 µs | Software envelope; not loaded qualification |
| V11 acceleration input | ±0.5 m/s² | Current input limit |
| Speed reference caps | +25 / -10 km/h | Software settings; not physical overspeed guarantees |
| Reverse entry | New explicit command after stable zero and ~2 s neutral | Implemented manual-controller semantics |
| Pi wheel stale / LOST | 50 ms / 1 s | Perception / Control agreed freshness policy |
| IMU LOST | 50 ms | State-interface policy |
| Receipt trip | Fourth outstanding pair in integrated mode | Implemented profile-9 rule; disabled in V11 |

## Appendix B. Core frame field reference

| Frame | Offsets | Contents |
|---|---|---|
| Data 0x01 | 0-3 | Marker, type and version |
| Data | 4-7 | Validity flags, reserved byte, sequence |
| Data | 8-11 | Legacy low 32 bits of IMU source time |
| Data | 12-23 / 24-35 | Gyro xyz rad/s / acceleration xyz m/s² |
| Data | 36-43 | Accumulated motor counts / signed wheel m/s |
| Data | 44-51 | Legacy wheel age / commanded steering rad / legacy steering age |
| Data | 52-53 | CRC over bytes 2-51 |
| Timing 0x03 | 4-7 | Sequence, source-presence bits, reserved |
| Timing | 8-15 / 16-23 | 64-bit report / IMU times in µs |
| Timing | 24-31 / 32-39 | 64-bit wheel latch / successful servo write times in µs |
| Timing | 40-41 | CRC over bytes 2-39 |

Data validity bits are IMU-valid (0), wheel-valid (1), steering-valid (2), legacy startup-settling indicator (3), legacy standstill (4), measured-steering (5), reset-seen (6), reserved (7). Bits 4/5 remain zero in this deployment. Startup settling is not calibration completion. Timing presence establishes that a source exists; it does not replace validity. Full command/status/diagnostic fields remain defined in the repository specifications; this appendix does not redefine them.

## Appendix C. Test and recording handoff

For each physical test, record firmware/profile and hashes, exact pin map, attached components, supply voltage, load/raised-wheel condition, command sequence, timestamps, raw capture and observed anomalies. Sensor-only tests can be performed disarmed with motor power disconnected. Actuator tests require reliable sensing and an accessible power disconnect. Do not infer a whole-system pass from an individual sensor test.

For Windows bench recording, close Arduino Serial Monitor and all other COM owners. Use the matching launcher/client and confirmed port; COM3 was used in prior tests. Binary integration uses 921600 baud; standalone readable scanners used 115200. Keep only one owner. Enter STOP before QUIT in manual V11. File saving and display refresh do not change the MCU's acquisition rate.

For a Pi decoder test, disconnect actuator power and use the COM/UART USB socket. Run the receive-only test from the package, retain its summary and raw capture, verify boot identity and matched 01/03 pairs, and check that valid timestamps advance. Do not launch a second serial process beside `apex_esp_bridge`. A decoder pass establishes parsing and transport observations, not actuator authority or reliable sensors.

## Appendix D. Evidence and source index

| ID | Material | Use in this report |
|---|---|---|
| E01 | Original V11 archive SHA and per-file manifest | Baseline provenance and original map |
| E02 | `evidence/2026-12-24/python_tests.txt` | Current 83-test host regression result |
| E03 | `evidence/2026-12-24/local_verification.json` | Local compile/check scope; no hardware test claim |
| E04 | `measurements/selection_manifest.json` and selected diagnostic CSV | Clean diagnostic filters, source hashes and version attribution |
| E05 | `measurements/imu_selection.json` and selected IMU CSV | Clean stationary statistics and source hashes |
| E06 | `measurements/report_summary.json` | Recomputed table values and exact example definitions |
| E07 | Actual static steering points supplied by owner | Accepted pulse-to-equivalent-angle mapping |
| E08 | Saved R6 KiCad source, ERC/DRC and manufacturing package | PCB design state; physical acceptance pending |
| E09 | Supplied Control v0.1, Perception v0.1 and state v0.4 PDFs | Initial and revised interface inputs |
| E10 | Perception Rev 2 replies and Control feedback supplied by owner | Decisions and unresolved integration boundaries |
| E11 | `github_ci_result.json` and linked Actions run | PASS: fresh C++, cross-language/receipt checks and all ten ESP builds |

Reference files: `docs/ESP_TO_PI_TELEMETRY_V1.md`, `docs/CONTROL_PROTOCOL.md`, `docs/STATE_V04_REVIEW.md`, `docs/PERCEPTION_DECISIONS_2026_11_09.md`, `docs/PROJECT_VERIFICATION.md`, and the dated evidence directory. Older documents retain historical proposals; this report's version labels and remaining-work register govern the present documentation release.

Public repository: [alyeldeenahmed/APEX-Embedded](https://github.com/alyeldeenahmed/APEX-Embedded). Related team repositories: [Control](https://github.com/Maxrwan/MPC_Controller_v1_IronManStyle) and [Perception](https://github.com/FatmaAshraf23/grad-perception). This report does not assert a fresh audit of their latest branches.
