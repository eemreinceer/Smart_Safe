# RC522 independent test — classic ESP32-WROOM DevKit

This separate PlatformIO project isolates an RC522 reader from ESP32-CAM,
its GPIO4 flash LED circuit, camera, cloud services and actuator control.
It does not load the safe's local secrets or modify the main firmware project.
The mapping is for classic ESP32-WROOM, not ESP32-S3/C3/C6 variants.

## Wiring (power off)

Disconnect RC522 completely from ESP32-CAM first. No FTDI, solenoid or DFPlayer
is used. Power the DevKit through its own USB connector only.

| ESP32-WROOM DevKit | RC522 |
|---|---|
| 3V3 | 3.3V |
| GND | GND |
| GPIO18 | SCK |
| GPIO19 | MISO |
| GPIO23 | MOSI |
| GPIO21 | SDA / SS |
| GPIO22 | RST |
| Unconnected | IRQ |

RST is now driven by GPIO22; remove the previous RST-to-3V3 jumper.
Use short wires and module pin labels, not assumed physical pin positions.
Never connect RC522 VCC or SPI signals to 5 V. No IO0-to-GND jumper is needed
for normal operation. Before connecting the reader, verify DevKit 3V3-to-GND
voltage; after wiring, check for a supply short with power removed.

## Build and upload

```bash
pio run -d /home/pipe/Smart_Safe/FIRMWARE/diagnostics/rc522_esp32devkit
```

Identify the DevKit USB port before uploading. The following command replaces
the firmware on that DevKit, so do not select the ESP32-CAM/FTDI port:

```bash
pio run -d /home/pipe/Smart_Safe/FIRMWARE/diagnostics/rc522_esp32devkit -t upload --upload-port /dev/ttyUSB_REPLACE
```

Monitor at 115200 baud; press EN/RST after opening the monitor if startup
messages were missed. SPI clock is 1 MHz, compared to 4 MHz in the safe firmware.
The hardware reset line is also different, so a successful test demonstrates
reader operation under these conditions; it does not by itself prove GPIO4 is
the cause of the ESP32-CAM failure.

## Interpret results

- Ten VersionReg reads show whether the response is stable.
- NXP MFRC522 versions normally report 0x91/0x92. The library also recognizes
  some clone versions; unknown versions are reported rather than declared ready.
- Self-test runs only for versions with a library reference; unknown or unstable
  versions skip the test. A failed test alone does not identify the cause.
- A UID after presenting a compatible card demonstrates end-to-end card reading.
  Remove and re-present the card to repeat; this test neither authorizes cards
  nor reads/writes card memory.
- Repeated 0xEE with no UID on this independent setup still requires checking
  reader-side supply, wires and card compatibility before declaring damage.

| Check | Result |
|---|---|
| DevKit 3V3 before reader connection | Pending measurement |
| Reader VCC/RST and wiring check | Pending measurement |
| Version samples | Pending hardware test |
| Self-test | Pending hardware test |
| Known compatible card UID | Pending hardware test |

Sources: [Espressif DevKitC guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32/esp32-devkitc/user_guide.html),
[MFRC522 library](https://github.com/miguelbalboa/rfid),
[NXP MFRC522 datasheet](https://www.nxp.com/docs/en/data-sheet/MFRC522.pdf).
