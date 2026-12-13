# STM32U5A5 Motion Health Band Framework

## Modules

- `Src/main.c`: Initializes peripherals, probes devices, and runs a cooperative loop.
- `STM32CubeIDE/Application/User/health_data.*`: Shared health snapshot for steps, motion state, PPG, heart rate, and sensor status.
- `STM32CubeIDE/Application/User/max30105_app.*`: MAX30105 I2C setup, FIFO sampling, and a simple beat-detection placeholder.
- `STM32CubeIDE/Application/User/nfc_health_app.*`: ST25DV64KC user-memory probe and NDEF Text publishing for phone reads.
- `STM32CubeIDE/Application/User/lsm6dso_app.*`: Existing IMU sampling and step counting support.
- `STM32CubeIDE/Application/User/gc9a01_display.*`: GC9A01 SPI display driver and a lightweight round health-band UI.

## Default Timing

- LSM6DSO motion sample and LED toggle: 200 ms
- MAX30105 PPG sample: 40 ms
- UART health summary: 1000 ms
- NFC EEPROM publish check: 10000 ms
- GC9A01 display refresh: 1000 ms, aligned with the UART health summary.

The NFC publish check is intentionally slow because ST25DV64KC user memory is EEPROM. The firmware writes an initial NDEF Text record at boot, then rewrites only when the phone-facing text changes. For high-rate live phone data, prefer the ST25DV mailbox / Fast Transfer Mode later.

The phone-facing NFC text is a human-readable snapshot:

```text
STM32 Health Band
Steps: 1234
Motion: Walking
Heart rate: 78 bpm
Heart confidence: 60%
PPG contact: Detected
Sensors: IMU OK, PPG OK, NFC OK
```

## I2C Address Notes

- MAX30105 default address: `0x57`, now routed to `I2C2`.
- ST25DV64KC user memory default address: `0x53`, routed to `I2C1`.
- ST25DV64KC system memory commonly uses `0x57`, routed to `I2C1`.

Because MAX30105 and ST25DV64KC system memory can both respond at `0x57`, they are intentionally split across two I2C peripherals:

- `I2C1 PB8/PB9`: LSM6DSO + ST25DV64KC
- `I2C2 PF1/PF0`: MAX30105

Override `MAX30105_I2C_HANDLE` or `NFC_HEALTH_I2C_HANDLE` in the corresponding driver `.c` file if the hardware is moved to another bus.

## First Bring-Up Checklist

1. Keep LSM6DSO working and confirm `HEALTH ... STEPS=...` appears on UART.
2. Connect MAX30105 to `PF1/PF0` and confirm `I2C2 found device at 0x57`.
3. Tune `MAX30105_LED_CURRENT_DEFAULT`, `MAX30105_FINGER_THRESHOLD`, and `MAX30105_BEAT_THRESHOLD` on real wrist data.
4. When ST25DV64KC arrives, verify I2C scan results before sharing the bus with MAX30105.
5. Read the NFC tag with a phone. It should expose an NDEF Text record containing the latest compact health summary.

## GC9A01 Display Wiring

The 8-pin GC9A01 module is wired as a 4-wire SPI display plus backlight control:

```text
GC9A01 GND  -> NUCLEO GND
GC9A01 VCC  -> NUCLEO 3V3
GC9A01 SCL  -> PA5 / SPI1_SCK
GC9A01 SDA  -> PA7 / SPI1_MOSI
GC9A01 RES  -> PA8 / GPIO reset
GC9A01 DC   -> PA6 / GPIO data-command select
GC9A01 CS   -> PA4 / GPIO chip select
GC9A01 BLK  -> PB0 / GPIO backlight enable
```

If the module labels `SCL/SDA`, treat them as SPI `SCK/MOSI`, not I2C. If the display stays dark but serial output is normal, first check `BLK`, `VCC`, `GND`, and whether `SCL/SDA` were swapped.

TouchGFX is not integrated in this project yet. This GPIO/SPI HAL UI is intentionally lightweight and fits the current bare-metal example. A real TouchGFX migration should be done as a separate CubeMX/TouchGFX project step with generated assets, screen classes, and a graphics task.
