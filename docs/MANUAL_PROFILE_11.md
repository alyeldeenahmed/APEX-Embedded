> Current V11 GPIO revision: encoder SDA/SCL 1/2; IMU SDA/SCL/INT 39/40/21; ESC 41; servo 42. See V11_OPPOSITE_HEADER.txt. Older ZIPs keep their previous pins.

# Explicit manual laptop profile 11

Selected by the user for stand testing with no automatic disarm. Build using
python tools/build_firmware.py --laptop-manual. The matching client is
LaptopTestLink in integrated_link.py and Start_Integrated_COM3.cmd.

This sketch is separate from integrated_car/profile 9. Profile 9 retains
its receipt watchdog, command deadline, sensor stops and watchdog. Manual
profile 11 does not register the application watchdog or queue/check telemetry
receipts. Status receipt-watchdog capability is false; the host sends no ACKs.
Commands use the same binary layout, but created/deadline timestamps are
logged rather than enforced. Diagnostic type 0x14 carries profile=11.

Manual mode does not invoke neutral/disarm for missing feedback, command
expiry, no motion, wrong direction, overspeed fault, or brake-response timeout.
Missing/invalid feedback holds last PWM with warnings; acceleration reference
integration pauses until usable data returns. Wrong-direction and failed reverse-entry conditions hold rather than disarm.
A valid zero speed under drive raises a no-motion warning while the controller
continues adjusting PWM; it does not freeze or disarm at the old 1.5 s threshold. Normal speed
reference caps, commanded deceleration to zero and signal endpoints remain.
Only explicit revoke/cancel, STOP, startup/reset or physical output/power
failure can change the enable state; power/reset is not a software guarantee.

An explicit STOP sends Revoke and requests neutral plus servo-pulse disable.
The normal QUIT/error/port-close path sends no stop in LaptopTestLink.
Session install in profile 11 attaches without neutralizing an existing output.
The client preserves the existing acceleration intent on steering-only attach.
DTR/RTS are deasserted before opening the laptop port, avoiding an intentional
serial-open reset. Board/driver behavior still needs physical confirmation.

Controller, endpoint and host tests cover a five-minute no-refresh/no-ACK run,
missing sensor and acceleration feedback holding output, steering continuity,
non-neutralizing attach, explicit revoke, no stop on client cleanup, and the
old deadline-expiry timing reproduction. These are software checks. The manual
profile is not an approved Perception/Control safety interface or road release.

V11 uses a continuous-output handoff for explicit acceleration changes,
forward deadband take-up before reference integration, average-speed direction
validation, and a provisional recording-based high-speed feedforward anchor.
Source for the anchor is integrated_20261206_015822_208134.jsonl, intent 10,
last two seconds: 6.623795 m/s / 1705.13596 us, speed stddev 0.03503 m/s.
That was a moving test rather than static calibration. The configured
endpoints and 25/10 km/h reference limits are unchanged.
