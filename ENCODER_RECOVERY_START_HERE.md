# V11.1 full integrated encoder-recovery revision

Firmware: `firmware/laptop_encoder_recovery/laptop_encoder_recovery.ino`.
Launcher: `Start_Encoder_Recovery_COM3.cmd`. Binary UART: 921600 baud.
The firmware identifies itself as **profile 1101**; original V11 is profile 11.
Use a fresh extraction folder so Arduino does not reopen an older same-named
sketch. This is a complete integrated candidate, not the slow encoder scanner
and not V12 body-acceleration control.

## Connections - original V11 GPIOs

| Device | Connection |
|---|---|
| MT6701 | VDD 3V3; GND common; SDA GPIO10; SCL GPIO11; ANALOG/PWM unused |
| MPU-6050 | VCC 3V3; GND and AD0 GND; SDA GPIO8; SCL GPIO9; INT GPIO7 |
| ESC | Signal GPIO4; common signal ground; BEC red lead separate from ESP USB power |
| Servo | Signal GPIO5; its verified external 6 V supply; common ground |

No GPIO or power-wire changes are requested. Software ownership changes:
encoder uses I2C0 / Wire, and IMU uses I2C1 / Wire1. They remain on separate
physical buses. Both drivers were changed together to avoid sharing a controller.

## Upload and check

1. Enter STOP in the old console if connected. Disconnect motor battery and
   keep it disconnected for the first sensor test. Close all COM3 windows.
2. Open the exact firmware file above in Arduino IDE. Keep all its headers in
   the same folder. Select ESP32S3 Dev Module / COM3 / 16 MB flash / QIO / OPI
   PSRAM / 3 MB APP-FATFS / USB CDC On Boot Disabled. Core 3.3.0 is used.
3. Upload. Close Arduino Serial Monitor. This sketch sends binary data, not
   readable text. Use the COM/UART USB socket as before.
4. Open `Start_Encoder_Recovery_COM3.cmd`. Confirm the banner says V11.1 encoder
   recovery and that the diagnostic profile is 1101. A profile mismatch rejects
   motion commands; upload the matching firmware rather than editing the check.
5. Leave the encoder still briefly, then turn the shaft/magnet slowly by hand.
   Successful acquisition should show address 0x06 or 0x46, READY, advancing
   timestamps/counts and available speed after the averaging window fills.
   A stationary healthy sensor may show valid zero; a failed read stays NA.
6. Keep the new JSONL capture. First establish sensor acquisition before
   reconnecting actuator power or issuing acceleration commands.

## Software changes

- Wait 50 ms for encoder startup before discovery.
- Clear the encoder bus using open-drain clocks and STOP, without EEPROM writes.
- Discover the two manufacturer-supported addresses, 0x06 and 0x46.
- Attempt real register transactions even if an address-only probe reports
  NACK; a failed empty probe does not veto a successful data read.
- Verify high register 0x03 then low register 0x04 at 100 kHz during discovery.
- Prefer repeated-start transactions; try STOP/START if those register reads fail.
- Require successful reads at the actual 400 kHz acquisition clock before READY.
- Keep the existing 400 us polling and 1000 us unambiguous-motion bound. A slow
  probe is never published as valid high-speed motion or a fresh speed sample.
- Reinitialize after repeated read failures without freezing acquisition forever.
- Show encoder link/address/errors even while the IMU is stale.

| Terminal link status | Meaning |
|---|---|
| WAITING / SEARCHING | Startup/discovery in progress |
| READY | Actual register reads succeeded at the acquisition clock; speed still needs fresh valid intervals |
| LINE_STUCK | SDA/SCL could not return high during bus clearing |
| NO_ACK | Neither supported address acknowledged |
| REGISTER_READ_FAILED | Bus setup or register transaction failed |
| FAST_READ_FAILED | Slow reads succeeded but acquisition-speed reads did not |

## Behavior and scope

All components remain included: encoder, IMU, steering and ESC commands. V11's
controller logic, static steering mapping, 25/10 km/h reference caps and manual
STOP behavior are retained. The original V11 files are preserved separately.
This revision does not claim to resolve the separate MPU interrupt/no-data fault
or to implement MPC's new body-acceleration semantics; those belong to V12 work.

**Manual V11 behavior still applies:** sensor/serial loss does not automatically
disarm this test profile. Missing feedback can retain the last PWM. STOP requests
neutral/disarm and disables servo pulses; closing the console is not STOP. Keep
motor power disconnected during diagnosis and accessible during later stand tests.

Core 01/03 telemetry, command and status layouts remain the same. Optional
128-byte diagnostic type 0x14 uses profile 1101; bytes 124/125 now carry encoder
address/link-state for this profile only. The matching host decoder is included.
Older strict diagnostic decoders must be updated before consuming this optional
variant; this is not a new jointly approved Perception diagnostic revision.

## Verification limits

The earlier working V10 and original V11 used byte-identical encoder driver
files. The recent recording proves failed acquisitions but not the root cause.
This revision changes the software initialization/transport paths and exposes
their outcomes. Compile/unit-test success does not prove a physical sensor ACK;
that must be confirmed from the next live capture. No missing sample is replaced
with an invented zero or a reused timestamp.
