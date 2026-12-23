# Routed PCB draft — 6 November 2026

Open APEX_Interface_Routed_DRAFT.kicad_pcb in KiCad PCB Editor.
This is one provisional board outline, with the known interface circuitry routed
and the power area intentionally empty. It is NOT a complete car PCB.

## Implemented copper

50 pads, 33 routed branches on two layers: ESP signal header J4, IMU J5, wheel J6,
actuator J7, buffer U2, R1-R5 and C1; J9 is an added protected-5-V/GND logic supply
entry. J9 is NOT a Pi power output and is not in the older system schematic.
Pin identifiers on J4 are GPIO names for a cable interface; they are not physical
ESP board header positions. All connector footprints are provisional 2.54 mm
through-hole patterns. The ESP module socket itself has not been laid out.

Outline: 165.1 x 101.6 mm, an arbitrary drafting envelope, not measured chassis dimensions.
Tracks: 0.25 mm for interface signals/low-current logic only; no motor or Pi load.
Regulator, supervisor/cutoff, OVP, F2/F3, Pi supply carrier, battery/ESC rated power
connections, ground planes and mounting holes are not implemented. No Gerbers provided.

## Checks and limits

KiCad 10.0.8 DRC reports zero violations and zero unconnected items for the objects
present in this draft. This does NOT cover missing power circuits, actual part fit,
thermal/current capacity, EMC, cable behavior or vehicle safety. The default rule set
ignores missing courtyards; no courtyard/real-body or schematic-parity sign-off is claimed.
The functional system schematic is not a fully synchronized PCB source.
No manufacturer purchase footprint is released by these provisional pad patterns.

U2 pad arrangement represents PDIP14 7.62 mm row spacing; verify real part/socket.
Axial resistor pads use 7.62 mm pitch; C1 uses 2.54 mm pitch. Supply-transition/no-pulse
behavior, ground return strategy and decoupling placement still require engineering review.
R5 is conditional on a compatible open-collector wheel sensor; channel B conditioning
is not defined. Do not connect a 5 V push-pull sensor output directly to ESP inputs.

UNPURCHASED_COMPONENT_SPECS.md and .csv list remaining procurement requirements.
The design cannot be completed for fabrication until those selected-part and mechanical
inputs are resolved. The image shows actual draft copper, not a proposed finished PCB.
