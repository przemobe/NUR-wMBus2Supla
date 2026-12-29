![](https://github.com/SzczepanLeon/wmbus-supla/blob/master/docs/logo.png)

# NUR-wMBus2Supla

A fork and branch used for the reimplementation of the wM-Bus 2 Supla gateway, based on the SX1262 radio
chip.

# Supported protocols
- Supla
- wM-Bus, 868.95 MHz, mode C1 and T1 (raw packet size limited to 255 bytes).
- Meters:
    - water
    - electricity
    - gas
    - heat

# Supported development boards

| Board | MCU | Radio Chip | Binary files |
| - | - | - | - |
| XIAO ESP32S3 & Wio-SX1262 | ESP32-S3 | SX1262 | xiao-s3-wio_firmware.* |
| M5Stack Unit C6L | ESP32-C6 | SX1262 | m5stack-unit-c6l_firmware.* |

# Installation
From the [Releases > Assets](https://github.com/przemobe/NUR-wMBus2Supla/releases) download and flash firmware file onto your board.

- For new instalations use *.firmware.factory.bin file (starting address 0x0).
- For OTA updates use *.firmware.bin file.

# Verified meters
- DIEHL/IZAR/SAP (wM-Bus, mode T1) water meter.
