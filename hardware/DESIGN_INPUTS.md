> Historical / separate-profile reference. Current manual V11 uses the opposite-header map in [the project record](../docs/PROJECT_RECORD.md). Do not use the older pins below for current V11.

# PCB design inputs and release gates

Recorded 6 November 2026.

## Owner inputs

- Requested a final vehicle schematic and PCB design with upper/lower-deck placement,
  pin connections, fuses and protection electronics.
- Rejected the proposed upper-deck carrier-only arrangement with lower-deck power harness.
  Owner subsequently selected ONE PCB handling power/protection and ESP32/sensor connections.
- Deck dimensions and mounting holes are not measured. Overall car width and wheelbase
  are envelope limits only, not a PCB outline or evidence of component clearance.
- Regulator, battery protection, fuse holders and battery remain unselected.
- Existing ESP32-S3 N16R8 development board and MPU-6050 breakout are purchased.

## Software-constrained signal allocations

| Function | ESP32 GPIO | Direction at ESP |
|---|---:|---|
| IMU SDA | 8 | bidirectional |
| IMU SCL | 9 | output |
| IMU interrupt | 4 | input |
| Wheel A | 5 | input |
| Optional quadrature B | 6 | input |
| Steering command PWM | 15 | output |
| ESC command PWM | 16 | output |

GPIO identifiers are not physical header positions. Development-board header spacing,
pin ordering and module antenna keepout must be verified before assigning a footprint.
Changing these GPIOs requires a corresponding firmware/configuration revision.

## Circuit decisions independent of PCB partition

- One 2S battery remains the proposed system source; 9000 mAh is the energy-budget target.
- Place main source fuse near battery positive; PCB location cannot justify leaving a
  long unfused battery cable. A harness-mounted fuse may remain necessary.
- Separate traction and electronics branches with appropriately sized supply/return paths.
- ESC BEC 6 V supplies the servo only after exact servo voltage compatibility is established.
- Regulated/protected 5 V supplies Pi and approved downstream loads.
- Preserve factory USB and CSI cables; these are not unverified PCB-routed high-speed links.
- A fuse does not replace overvoltage protection or per-cell battery protection.
- Whole-pack current, wire/connector ratings and fault interruption must be established
  before sizing high-current PCB copper. Do not assign trace widths from ESC nameplate alone.
- A basic cutoff may remove Pi power abruptly. Controlled shutdown and critical-fault
  interruption need separate requirements, as described in docs/DESIGN_RELEASE.md.

## Design deliverables after partition is confirmed

1. Hierarchical KiCad schematic: power entry, branch protection, regulation/OVP,
   battery supervisor/disconnect, MCU interface, sensor connectors and actuator outputs.
2. Net/connector schedule distinguishing physical manufacturer pinouts from our harness labels.
3. BOM with exact manufacturer part numbers, local supplier candidates and selection status.
4. Footprint verification against actual purchased parts and connector mating faces.
5. Dimensioned upper/lower-deck placement and inter-deck harness drawing.
6. PCB placement/routing after outline, mounting holes, copper stackup and clearances are known.
7. ERC/DRC review, fabrication/assembly outputs and power-up test procedure.

Do not label preliminary files as fabrication-ready or export a purchase-ready BOM
while power protection, footprints or mechanical dimensions remain unresolved.
Physical validation remains a later phase and is not claimed by electrical-rule checks.
