# Remaining project work and decisions

## Immediate: sensor wiring revision

- [x] Move V11 signal allocations to the opposite header; encoder GPIO1/2.
- [x] Replace hardcoded actuator GPIOs with the configured ESC/servo pins.
- [x] Compile the revised V11 and check pin consistency.
- [ ] Upload the revised sketch after rewiring with power disconnected.
- [ ] Capture IMU only, encoder only and both together while disarmed.
- [ ] Resolve repeated IMU bus faults and encoder read errors; verify pull-ups,
      soldering, power and scheduling without declaring the cause prematurely.
- [ ] Confirm axes, encoder direction and final mechanical installation.

## Power and mechanical owner: Aly / Embedded

- [ ] Select exact battery-to-Pi regulator and qualified Pi power interface.
- [ ] Specify overvoltage strategy, per-cell cutoff/monitoring and shutdown behavior.
- [ ] Size fuses, conductors, connectors and DC disconnect from actual loads.
- [ ] Qualify regulator startup, load steps, low-battery operation and temperatures.
- [ ] Inspect fitted suppression/decoupling; select additional filters from evidence.
- [ ] Complete deck dimensions, retained mounts, cooling and harness separation.
- [ ] Measure IMU/LiDAR/axle positions and tyre loaded rollout.
- [ ] Reassess runtime for purchased 5200 mAh battery using measured whole-car power;
      do not carry forward the earlier 7000-9000 mAh runtime estimate as a result.

## Embedded actuator validation

- [ ] Preserve static steering measurements; obtain dynamic lag/rate/backlash evidence.
- [ ] Confirm ESC brake/reverse entry and neutral behavior for the fitted unit.
- [ ] Measure requested versus achieved acceleration/deceleration on the ground.
- [ ] Determine current/temperature envelope and usable speed/steering limits.
- [ ] Calibrate drive-without-motion detection if adopted; no guessed timeout.

## Joint Perception / Control integration

- [ ] Archive the successful Pi decoder capture and its setup information.
- [ ] Validate Perception's own demultiplexer, boot pairing and duplicate rejection.
- [ ] Agree ROS command/status relay types, QoS, reconnect and authority ownership.
- [ ] Validate source-clock mapping and uncertainty, including constant-delay checks.
- [ ] Deliver geometry and actuator-model delay/limits from measurements.
- [ ] Agree negative acceleration, reverse authorization and rollback policy.
- [ ] Finalize command freshness, receipts, emergency flags, neutral/brake/steering
      response, rearming and ESP/Pi reset behavior for autonomous use.
- [ ] Test the agreed production safety profile separately from manual V11.
- [ ] Run end-to-end ROS, estimator, MPC and loaded vehicle acceptance tests.

Optional diagnostics, timing-v2/direction extensions, 200 Hz streaming and
IMU-gap prediction require explicit peer adoption. They are not prerequisites
to claiming only the narrower receive-only decoder test succeeded.

## Documentation continuation

- [x] Establish architecture, current components, pin map and evidence categories.
- [x] Record owner measurements and outstanding decisions.
- [ ] Index sanitized actual captures with reproducible summaries.
- [ ] Replace provisional power blocks with reviewed part numbers and diagrams.
- [ ] Produce final team handoff PDFs from the reviewed living project record.
- [ ] Record final revision, configuration and acceptance signatures after tests.
