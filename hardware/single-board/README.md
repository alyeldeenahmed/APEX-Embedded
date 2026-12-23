# APEX single-board design draft

Owner selected one PCB for power/protection and ESP32/sensor interfaces on 6 November 2026.
The KiCad schematic is a **system connectivity draft**, not the final electrical circuit.
Custom blocks describe functional interfaces. They do not establish manufacturer pinouts,
footprints, transistor-level protection, PCB copper ratings or physical header numbering.
No fabrication files or routed PCB are released.

## Board architecture

Use the purchased ESP32 development board. Power entry/disconnect, traction feed,
electronics branch fuse, regulator and output protection occupy a dedicated power zone.
Place low-current sensor interfaces and buffered actuator signals in a separate zone.
Keep ESP antenna at the board edge. Exact zones/clearances depend on selected parts.
Use an external source fuse near the battery even when other protection is on PCB.

## Connections intentionally outside this PCB

Motor-to-ESC leads; BEC-to-servo power/return; Pi-to-ESP USB; LiDAR adapter and USB;
camera CSI; Pi cooler. Keeping these cables does not require a second PCB.
A rated external traction distribution harness may be required if the board fabrication
process cannot carry the verified motor current. Do not route motor current yet.

## Still required before circuit/PCB completion

- Actual regulator, supervisor/disconnect, OVP and fuse/disconnect part selections.
- Exact protected cell-tap input circuit and Pi shutdown interface.
- Connector part numbers and physical mating-face pin assignments.
- ESP board header spacing/pin map and MPU breakout supply confirmation.
- Wheel sensor choice, direction capability and output conditioning.
- Servo/ESC input-level verification and power-off/no-pulse behavior.
- Board outline, mounting holes, deck separation and component heights.
- Current envelope, copper stackup, thermal/clearance design, then ERC/DRC and prototype tests.

R5 is ONLY the bare open-collector A3144 option. Its sensor-local decoupling and
second-channel conditioning must be completed after sensor selection. No I2C pull-up
values are released until existing breakout pull-ups and cable capacitance are checked.
The U2 buffer is not an independent safety interlock. Fuse ratings remain unselected.

## Draft reference mapping

This draft has its own references: U1 supervisor, U2 PWM buffer, U3 regulator,
U4 output protection; J3 Pi power, J4 ESP interface, J5 IMU, J6 wheel, J7 actuator
signals, J8 external BEC harness. Older proposal reference numbers differ.
Do not mix drawing revisions. Exported netlist was compared with all 72 connected
entries in connection_schedule.csv with zero mismatches. This is connectivity
checking only, not an ERC/DRC or electrical safety acceptance.
