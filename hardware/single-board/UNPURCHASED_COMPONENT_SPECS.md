# Unpurchased components: procurement specification

6 November 2026. Egypt suppliers: RAM, Flux, Lampatronics, Future and Micro Ohm.
Only ESP32 and MPU purchase is explicitly confirmed; verify ownership of Pi, camera, LiDAR, cooler, ESC, motor and servo before ordering duplicates. This list covers remaining power/interface/harness items and conditional accessories.

Numbers labelled targets or evaluation stock are not final operating limits.

## P01 — Main battery

- Quantity: 1.
- Specification: Standard 2S LiPo; 7.4 V nominal, 8.4 V fully charged; 9000 mAh target.
- Required evidence: Manufacturer current ratings and usable capacity; dimensions, weight, balance lead and main plug; no LiHV substitute.
- Status: Exact pack unselected; 30-minute runtime is estimated, not guaranteed.

## P02 — Balance charger

- Quantity: 1.
- Specification: Supports standard 2S LiPo with individual-cell balancing and storage mode; 8.4 V final pack voltage.
- Required evidence: Main/balance adapters match selected battery; charge current must follow pack maker; AC supply included or specified.
- Status: Unselected; a generic 8.4 V wall adaptor is not the complete RC balance-charging solution.

## P03 — 5 V DC/DC regulator

- Quantity: 1.
- Specification: Regulated 5 V, >=5 A continuous in installed conditions; qualification input 6.4-8.4 V.
- Required evidence: Documented dropout, thermal derating, startup/step-load response, ripple, efficiency, reverse-polarity behavior; secure PCB/module footprint.
- Status: Unselected; advertised 5/6 A alone is insufficient; 6.4 V is a test endpoint, not an approved cell cutoff.

## P04 — 5 V overvoltage/current protection

- Quantity: 1.
- Specification: Passes >=5 A continuous with low voltage drop; overvoltage disconnect and coordinated overcurrent behavior.
- Required evidence: Threshold tolerance and overshoot must protect Pi and all downstream loads; startup/inrush, reverse current and fault recovery documented.
- Status: Exact circuit and thresholds unselected; a fuse does not replace this function.

## P05 — 2S per-cell supervisor / cutoff

- Quantity: 1 system.
- Specification: Measures each cell; warning before cutoff; independently interrupts load on critical fault.
- Required evidence: Current rating above verified continuous/peak load and compatible with ESC transients/regeneration; low standby draw; hysteresis/latching prevents reboot cycling.
- Status: Unselected; 13.66 A is average planning estimate, not a sufficient BMS rating; reject whole-vehicle 4 A board.

## P06 — Controlled shutdown interface

- Quantity: 1 circuit.
- Specification: Warn/control interface compatible with Pi/ESP 3.3 V logic; graceful shutdown before normal low-battery disconnection.
- Required evidence: Defined power-good, shutdown request and acknowledgement behavior; reserved shutdown energy; immediate critical-fault cutoff independent of software.
- Status: Unselected; no balance tap directly to GPIO; firmware/interface work follows selection.

## P07 — Main source fuse F1 and holder

- Quantity: 1 holder + spare fuses.
- Specification: Covered DC fuse holder near battery positive; DC voltage and interrupt rating suit pack fault current.
- Required evidence: Fuse time-current curve coordinated with conductor/connector ratings, motor starting and ambient temperature.
- Status: 20/25/30 A are evaluation stock only; no final fitted rating; holder >=30 A only if chosen circuit remains within its rating.

## P08 — Electronics input fuse F2 and holder

- Quantity: 1 + spares.
- Specification: DC fuse and holder for converter input branch; current rating coordinated with wiring and inrush.
- Required evidence: At 25 W output, 6.4 V and assumed 88% efficiency input is about 4.44 A; verify real peaks/losses.
- Status: 7.5 A is provisional evaluation stock, not a released value.

## P09 — Protected output fuse F3 / equivalent

- Quantity: 1 circuit.
- Specification: 5 V branch protection coordinated with eFuse/carrier; suitably low resistance at required load.
- Required evidence: Thermal derating and voltage-drop budget; protect smallest downstream wire/contact.
- Status: 5 A is evaluation stock only, not a guaranteed full-load installation rating.

## P10 — Service disconnect

- Quantity: 1.
- Specification: DC-rated switch/disconnect for selected pack, actual load current and interruption duty.
- Required evidence: Accessible, insulated and mechanically secure; verify load-break specification, not just AC rating.
- Status: Unselected; separate emergency-stop behavior requires vehicle-level agreement.

## P11 — PWM buffer

- Quantity: 1 + optional spare.
- Specification: TI SN74AHCT125N, PDIP-14; 4.5-5.5 V supply; TTL-compatible inputs.
- Required evidence: Use protected 5 V, verify actuator accepts 5 V PWM; optional DIP14 socket, 7.62 mm row spacing.
- Status: Defined circuit; proposed part; no automatic HC125 substitution.

## P12 — Pulldown resistors

- Quantity: 2 + spares.
- Specification: 10 kohm, 1%, >=0.25 W, axial through-hole.
- Required evidence: R1/R2 at PWM inputs; actual lead pitch/body fits selected footprint.
- Status: Defined value.

## P13 — Series resistors

- Quantity: 2 + spares.
- Specification: 220 ohm, 1%, >=0.25 W, axial through-hole.
- Required evidence: R3/R4 on buffered ESC/servo outputs; verify signal waveform later.
- Status: Defined value.

## P14 — Hall pull-up resistor

- Quantity: 1 per selected open-collector channel.
- Specification: 4.7 kohm, 1%, >=0.25 W to 3.3 V.
- Required evidence: Only for compatible output circuit; module may already contain a 5 V pull-up needing removal/conditioning.
- Status: Conditional; not universal for TCRT5000 modules.

## P15 — Decoupling capacitors

- Quantity: 1 buffer + 1 per bare Hall sensor.
- Specification: 100 nF ceramic, X7R preferred, >=16 V; proposed through-hole 2.54 mm pitch for buffer.
- Required evidence: Place adjacent to IC/sensor supply; exact lead pitch checked before PCB order.
- Status: Defined value; original 25 V purchase suggestion also acceptable.

## P16 — Bulk/filter capacitors and transient protection

- Quantity: TBD.
- Specification: Values/voltage/ripple ratings determined by chosen regulator, load transient and protection circuit.
- Required evidence: Regulator stability, inrush, discharge path, ESC transient clamp energy; no arbitrary TVS part or large capacitor added.
- Status: Do not purchase until circuit selected.

## P17 — Wheel sensor / direction arrangement

- Quantity: 1 arrangement.
- Specification: Direction-capable shaft sensing for signed wheel speed; conditioned outputs <=3.3 V at ESP pins.
- Required evidence: Counts/revolution, shaft maximum speed, quadrature phase and mounting; a single A3144/TCRT5000 channel cannot determine direction.
- Status: Exact sensor unselected; optional channel B reserved on GPIO6.

## P18 — Power connectors

- Quantity: As harness requires.
- Specification: Polarised and locking/retained; documented DC current rating at wire gauge and temperature.
- Required evidence: Battery plug must match pack; genuine XT60/XT30 are candidates, not universal PCB footprints; electronics path rated for input/output load.
- Status: Select exact manufacturer/part and PCB or cable version before layout release.

## P19 — Signal connectors

- Quantity: IMU 6-way; wheel 4-way; actuator 3-way; ESP interface as needed.
- Specification: Keyed/locking preferred; paired mating housings and crimp contacts; 3.3/5 V sensor signals.
- Required evidence: Pin orientation documented from mating face; different functions labelled; 2.54 mm generic headers in PCB draft are placeholders.
- Status: Exact connector family unselected.

## P20 — Pi power carrier/connector

- Quantity: 1.
- Specification: Secured supply path with total >=5 A capability and verified sharing across contacts.
- Required evidence: Pi physical 2/4 for +5 V and 6/9 for return in present proposal; rated contacts/copper; no simultaneous USB-C power.
- Status: Unselected; avoid loose Dupont power leads.

## P21 — ESP mounting sockets/interface harness

- Quantity: 1 set.
- Specification: Matches actual purchased N16R8 board header counts, spacing and physical pin order.
- Required evidence: USB access, antenna keepout, retention and orientation; draft uses separate signal interface connector.
- Status: Dimensions not measured; do not order generic DevKit footprint by name alone.

## P22 — Wires and insulation

- Quantity: Measure harness lengths + service allowance.
- Specification: Flexible stranded copper; starting proposals 12-14 AWG traction, 18 AWG electronics; signal cable selected for connector.
- Required evidence: Final ampacity, voltage drop, insulation, routing and fuse coordination; heat-shrink and strain relief.
- Status: Starting sizes only; no motor current through signal grounds.

## P23 — Peripheral cables

- Quantity: If not already owned.
- Specification: Pi USB-A to ESP COM USB-C data cable; LiDAR original adapter/USB; Pi 5 22-to-15 camera ribbon; matching cooler cable.
- Required evidence: Exact connector orientation, cable lengths and body clearance.
- Status: Retain factory high-speed cables; no custom USB/CSI PCB routing in this revision.

## P24 — PCB and mounting hardware

- Quantity: 1 board + standoffs/fasteners.
- Specification: Provisional two-layer layout; final copper weight/stackup, thickness, trace rules and thermal design after current analysis.
- Required evidence: Dimensioned outline, holes, creepage/clearance, antenna keepout, vibration restraint and connector access.
- Status: Do not fabricate the draft; even 2 oz copper is not proof of motor-current capacity.

## P25 — Optional independent cell alarm

- Quantity: 1 optional.
- Specification: Compatible with 2S balance connector; individual-cell display/alarm.
- Required evidence: Verify connector polarity; supervised test aid only.
- Status: Does not replace per-cell cutoff or Pi shutdown.

## P26 — Bench equipment

- Quantity: Borrow or buy.
- Specification: Multimeter; current-limited supply suited to branch tests; logic analyser; appropriately rated current/power logger.
- Required evidence: Motor-current logger, connectors and leads rated for expected peaks; measure on hardware later.
- Status: Tools, not vehicle PCB components.

## Main vehicle parts: if not already purchased

Pi 5, Camera Module V2, RPLIDAR A1M8 with original adapter, Pi-compatible active
cooler, THW-1060-RTR ESC (owner label: 2-3S LiPo, SBEC 6 V/3 A), Tamiya 54358
motor and exact Carson CS-6 servo are the current design inventory. Do not
substitute variants without reviewing interfaces and power budget. Motor full-pack
8.4 V compatibility and exact servo voltage/stall current remain unresolved.

## Reference basis

- TI buffer supply, package and thresholds: https://www.ti.com/product/SN74AHCT125
- Pi supply and connector documentation: https://www.raspberrypi.com/documentation/computers/raspberry-pi.html
- Regulator candidate and input-dependent continuous-current/dropout curves: https://www.pololu.com/product/5571

The regulator candidate is not confirmed locally available or qualified at our load.
Final protection thresholds, fuse sizes, copper widths and footprints require exact
part selection and engineering review; this specification does not invent them.
