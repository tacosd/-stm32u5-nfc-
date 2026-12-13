# STM32U5A5 Health Band Project Handoff

This note is for continuing development in a fresh Codex conversation.

## Project Path

`E:\STM32Cube\Repository\STM32Cube_FW_U5_V1.8.0\Projects\NUCLEO-U5A5ZJ-Q\Examples\GPIO\STM32U5_HealthBand`

Build directory:

`E:\STM32Cube\Repository\STM32Cube_FW_U5_V1.8.0\Projects\NUCLEO-U5A5ZJ-Q\Examples\GPIO\STM32U5_HealthBand\STM32CubeIDE\Debug`

Build command:

```powershell
$env:Path='E:\STM32CubeIDE_2.1.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin;' + $env:Path
mingw32-make -j8 all
```

## Hardware

Board: `NUCLEO-U5A5ZJ-Q`

Main modules:

- `LSM6DSO`: accelerometer/gyro, steps, motion state, wake interrupt
- `MAX30105`: PPG heart rate, signal quality, demo SpO2
- `ST25DV64KC / ANT7-T-25DV64KC`: NFC tag, phone reads health record link/data
- `GC9A01`: 240x240 round SPI display with BLK backlight control
- `DHT11`: environment temperature/humidity

Current recommended wiring:

- `LSM6DSO` should be back on `I2C1`, not I2C3.
- `LSM6DSO INT1 -> PA1`
- `MAX30105` uses `I2C2`: `PF1 SCL`, `PF0 SDA`
- `MAX30105 INT -> PC2`
- `ST25DV64KC` is on I2C bus used by the NFC code, currently working
- `DHT11 S -> PA0`
- `GC9A01` uses SPI display wiring already working; BLK is controlled by GPIO for screen off/backlight

Important note:

`I2C3` was only used for the attempted LPBAM demo. That code path has now been removed from the main project, so main LSM6DSO features expect `I2C1`.

## Implemented Features

Core health band features currently implemented:

- Step counting via `LSM6DSO`
- Motion state: still/move/walk/run style display; running is inferred from step cadence using a <=500 ms step interval and a 3 s hold
- LSM6DSO motion interrupt wake-up on `PA1`
- MAX30105 heart rate detection
- PPG debug output
- Signal quality value
- Demo-level SpO2 display
- DHT11 temperature/humidity reading
- RAM-based recent 10 environment samples for chart display
- ST25DV64KC NFC publishing/readable by phone
- GC9A01 round screen UI using LVGL, now starting on a dedicated function menu
- USER button menu navigation with single-click, double-click, and long-press actions
- Screen timeout/backlight off
- Wake screen by USER button or obvious motion
- MAX30105 shutdown while screen is off, reinit on wake
- Heart-rate measuring page keeps screen awake while finger is detected/measuring
- STOP0/STOP2 low-power experiments
- RTC periodic wake-up
- Serial `HEALTH` output containing steps, motion, HR, PPG, SQ, SpO2, environment, power state
- ENV page UI polish: house icon beside `ENV`, temperature rendered as `°C` style, temperature trend scaled 0-40 C
- WeChat Pay QR page as page 7, using a 184x184 RGB565 color asset stored in Flash
- Overview page UI polish: `STILL` moved slightly upward, USB badge moved slightly upper-right, HR text/icon changed to a stronger red using a local LVGL red/blue channel compensation color
- USER long-press SOS mode: hold USER for 3 s to enter a locked urgent SOS LVGL screen, normal page switching is blocked, hold USER for 3 s again to exit; SOS mode forces physical display on, LVGL unpaused, and screen refresh enabled. High-frequency SOS animation was disabled after it could freeze display refresh on hardware; current safe animation only swaps the `SOS` text color once per second.
- GC9A01 SPI transmit paths now use a finite 100 ms timeout plus SPI abort on error instead of `HAL_MAX_DELAY`, so display faults should not permanently block the main loop.
- SOS LVGL page avoids rounded borders, rounded pills, progress bars, and ring arcs after a hardware HardFault in LVGL `draw_border_complex`; it now uses safe labels, straight warning bars, and a simple line-based warning icon, with the `SOS`/warning text colors swapping every 0.5 s.
- Motion page UI polish: step count now has a `STEPS` caption, distance and calories are split into left/right metric labels, route/energy icons were added, and the lower motion activity strip is kept short so it no longer covers the distance/calorie values while moving. The LVGL motion page now displays distance in meters and calories with one decimal place for short walking demos, e.g. about `13m / 0.5kcal` at 18 steps. A bug where the motion page cleared `left_value_label`/`right_value_label` after creating them was fixed; that bug allowed the main step count to update while distance and calories stayed stuck at their initial `0m / 0.0kcal` labels.
- The LVGL UI boots into a Chinese `功能菜单` instead of opening directly on the overview page. Single-click selects the next menu item, double-click enters the selected page, and double-click inside a page returns to the menu.
- A stopwatch page was added. On the stopwatch page, single-click starts/pauses timing; holding USER for at least 1 second but less than the 3-second SOS threshold resets it. A running stopwatch keeps the screen awake.
- Chinese UI text uses local subset fonts: `lv_font_cn16`, `lv_font_cn16_extra`, `lv_font_cn20`, `lv_font_menu16`, and `lv_font_menu20`. Current Chinese coverage includes menu guidance, overview labels, heart-rate status, motion states, environment labels, NFC prompt, stopwatch status, and page titles.
- Board user LED diagnostic blinking is disabled by default with `BOARD_LED_DIAG_ENABLE 0U`; the old GPIO demo LED1/LED2 toggles can be re-enabled only when debugging is needed.
- Battery ADC voltage and percentage monitoring was removed because no divider resistors are currently available. `PA3/A0` is free again.
- The UI now displays `USB` while an ST-LINK debugger session is actively attached and `BAT` while running standalone. This is a software approximation: because both ST-LINK USB power and battery -> MT3608 power present 5 V to the board, a power-only USB cable without an active debug session cannot be distinguished and will display `BAT`.
- MAX30105 heart-rate tracking now uses finger-presence hysteresis (separate enter/exit thresholds), resets finger settling after shutdown/wake, removes the minimum and maximum RR values from a full four-sample history, and smooths accepted BPM updates to reduce display jumps.
- The startup menu is one dedicated screen containing all seven functions in a compact vertical list. A USER single-click moves the highlight, a double-click enters the highlighted function, and a double-click from any function returns to the same menu. Functional pages do not contain their own menus.
- The menu icon overflow was fixed by creating icons directly at their final 15 px size instead of shrinking a 20 px container after its child shapes were created. The `健康主页` item now uses the menu font that contains all four glyphs, and the bottom click guidance is moved upward to stay inside the round-screen safe area.
- The old hand-authored menu fonts were replaced with regenerated SimHei-style bitmap subsets whose glyph bitmaps are stored in Unicode order. `lv_font_menu16` now covers every Chinese character used by the seven menu items and click guidance; `lv_font_menu20` covers the menu title. This fixes the remaining distorted/mismatched Chinese glyphs seen on hardware.
- The 20 px menu-title font must use a continuous 400-bit bitmap (50 bytes per glyph). An earlier generated version incorrectly padded each 20-pixel row to 24 bits, which produced horizontal noise on hardware; `lv_font_menu20` now uses the correct packed layout.
- A passive high-level-trigger buzzer module is assigned to `PA3/A0` using `TIM2_CH4` PWM. Wiring: `VCC -> 3V3`, `GND -> GND`, `I/O -> PA3/A0`. Entering SOS loops an original non-blocking melodic alert: two rising arpeggios followed by a descending phrase and a short pause. Exiting SOS stops it immediately. SOS loudness is now normal volume at 50% PWM duty after being restored from the earlier quiet 3% setting. PWM frequency is changed only at note boundaries, avoiding tone distortion from repeatedly resetting the timer counter.
- Buzzer idle leakage was reduced after JP5 testing showed the connected module raised STOP2 current from about 0.07 mA to 0.46 mA. Outside active notes, TIM2 is now clock-gated and PA3 is placed in analog mode with no pull. Before a note starts, PA3 is restored to `TIM2_CH4` alternate-function PWM mode.
- MAX30105 recovery is hardened: register I/O retries up to three times, power-mode writes are read back and verified, STOP0 entry waits until sensor shutdown is confirmed, stale SpO2 is cleared on faults/shutdown, and a failed reinitialization no longer leaves the sensor permanently offline. While the screen is on, an offline MAX30105 is retried every 5 seconds.
- MAX30105 heart-rate detection was tuned to reduce false 40-50 BPM readings caused by missed alternate pulse peaks. The adaptive beat threshold margin was reduced from 25% to 12.5%, the maximum supported rate was extended by lowering the minimum RR interval to 350 ms, and an isolated RR interval close to twice the established rhythm is corrected as one missed beat before plausibility filtering. Genuine sustained low-rate readings are not blindly doubled.
- Hardware `PPGDBG` logs later showed startup values around 35-37 BPM because the detector required the AC waveform to cross a negative rearm level; on this module the trough could remain slightly positive, so every second pulse was skipped before a valid rhythm existed. Beat rearming now uses a conventional hysteresis level at one third of the positive detection threshold, while the 350 ms refractory interval prevents immediate double counting.
- Further logs showed that an already established 45-49 BPM half-rate rhythm rejected a newly detected intermediate pulse as an implausibly short RR, permanently locking the filter at half rate. The detector threshold is now 87.5% of the mean absolute AC level, and when a mature slow RR history above 1100 ms receives a new interval at 40-60% of that average, the stale half-rate history is cleared and the faster rhythm is reacquired. `PPGDBG` now prints `AVG=<ms>` for direct RR diagnosis.
- Follow-up `AVG` logs showed the first half-rate recovery was too aggressive: one secondary pulse notch reset a correct `AVG=1114 ms` rhythm to `592 ms`, after which BPM climbed toward 110. The threshold is now 106.25% of mean absolute AC, half-rate recovery applies only to established averages of at least 1250 ms, and two matching half-interval candidates within 5 seconds are required before rebuilding the rhythm.
- GC9A01 low power now controls the display controller as well as the backlight. Screen-off aborts any pending SPI transfer, turns BLK off, then sends `DISPOFF (0x28)` and `SLPIN (0x10)`. Wake sends `SLPOUT (0x11)`, waits 120 ms, sends `DISPON (0x29)`, waits 20 ms, and only then enables BLK. Initialization and sleep state flags prevent sleep commands from disturbing startup.
- LSM6DSO now changes sensor power dynamically with the screen state. Screen-off powers the gyroscope down and lowers the accelerometer from 104 Hz to 26 Hz while retaining the INT1 motion wake-up route. The wake threshold is about 188 mg, balancing wrist-raise sensitivity and false wake-ups. Waking the screen restores both accelerometer and gyroscope to 104 Hz.
- LSM6DSO screen-off mode switching now masks INT1 during the ODR transition, waits for the low-rate accelerometer to settle, and clears stale sensor/EXTI flags before entering STOP0. The IRQ handler also verifies the `WU_IA` bit in `WAKE_UP_SRC` before waking the display, preventing an ODR-change edge from immediately turning the screen back on.
- LSM6DSO sampling is guarded against occasional invalid all-zero accelerometer frames. A frame with acceleration magnitude below 200 mg is now ignored for motion/step filtering, so `A=0,0,0` no longer forces `MOVING` or poisons the step detector. After three consecutive invalid accelerometer samples, the firmware re-applies the active/screen-off LSM6DSO mode and wake interrupt configuration, resets the acceleration filter, and releases the motion state back to `STILL`.
- A hidden LVGL system self-test page is available without changing the seven-item main menu. Hold USER for 1-3 seconds while the function menu is visible to open it; double-click returns to the menu, while the existing 3-second SOS action remains unchanged. The page reports `OK/ERR` for IMU, PPG, NFC, DHT, display, and buzzer, and shows the compiled low-power mode (`STOP2` currently).
- The self-test page title and exit hint are Chinese (`系统自检`, `双击退出`) using a dedicated 16 px SimHei subset font. Module names and `OK/ERR` remain concise English abbreviations for readability on the round display.
- The panel's LVGL path displays ordinary RGB red values with a blue-purple cast, so self-test `ERR` and all heart-page red accents now use the same hardware-verified `LVGL_COLOR_PANEL_RED (0x3D2DFF)` compensation already used by the overview heart-rate indicator.

Current LVGL navigation:

- Startup view: Chinese function menu
- Menu single-click: select next item
- Menu double-click: enter selected page
- Page double-click: return to menu
- Any normal view, USER hold 3 seconds: enter/exit locked SOS mode

Functional pages (`P1/7` to `P7/7`):

1. `健康主页`: overview, time/date, steps, motion, HR, temperature, humidity
2. `心率`: PPG, heart rate, signal quality, demo SpO2
3. `运动`: steps, motion state, distance, calories, activity trend
4. `环境`: DHT11 temperature/humidity and recent trend
5. `NFC`: ST25DV health record prompt
6. `秒表`: start/pause and reset controls
7. `支付`: WeChat Pay color QR code

## Web Health Record

The phone-facing health record is a standalone static page:

`web/health_record.html`

It is designed for the NFC tag to publish a URL containing the current health-band state as query parameters. The page parses the URL locally and does not need a backend database.

Current web UI:

- Responsive Chinese personal health record dashboard for desktop and mobile
- Minimal green health style with restrained sensor-terminal/technology decoration
- Current heart rate, heart confidence, finger contact, SpO2, steps, motion, temperature, humidity, and sensor connection state
- User profile fields stored in browser `localStorage`
- Default demo user name: `张三`
- Default device/patient ID: `STM32U5A5-BAND-001`
- Health score ring and current status labels
- Trend selector for heart rate, SpO2, steps, and environment readings
- Local history table, keeping the latest 30 URL reads
- Reads opened less than 3 seconds apart are treated as the same record to reduce duplicates
- Current-record FHIR JSON export
- Historical FHIR JSON export
- Historical CSV table export for Excel/WPS
- Clear-history action
- Light/dark color-scheme support

The NFC URL currently includes:

```text
sos
steps
motion
hr
conf
finger
spo2
spo2v
sq
temp
hum
env
pwr
bat
batv
imu
ppg
nfc
```

SOS web synchronization is implemented:

- Entering SOS sets `HealthData_t.sos_active = 1`.
- Exiting SOS sets it back to `0`.
- `HealthData_FormatNfcUrl()` publishes this as `sos=1` or `sos=0`.
- `sos_mode_set()` immediately attempts to rewrite the NFC URI when SOS changes instead of waiting only for the periodic NFC publish interval.
- When the page receives `sos=1`, it displays a high-priority red SOS panel containing the user/device identity and read time.
- Normal health metrics remain visible below the SOS panel as supporting information.
- SOS state is included in browser history, CSV export, and FHIR export.
- After the user holds USER for 3 seconds to leave SOS, the phone must read the NFC tag again to open the updated `sos=0` URL and return to the normal health-record appearance.

The current firmware base URL is defined in `Src/main.c`:

```c
#define HEALTH_RECORD_WEB_URL "http://10.138.145.147:54321/health_record.html"
```

This is a temporary LAN address. School Wi-Fi uses DHCP, so the computer IP can change. If the IP changes, update `HEALTH_RECORD_WEB_URL`, rebuild/flash the firmware, and restart the local web server. A public static host such as GitHub Pages is the recommended long-term solution.

Run the local web server from the project root:

```powershell
python -m http.server 54321 --bind 0.0.0.0 -d web
```

Local PC test:

```text
http://127.0.0.1:54321/health_record.html
```

Phone test uses the computer's current WLAN IPv4 address:

```text
http://<PC-WLAN-IP>:54321/health_record.html
```

Important web behavior:

- Opening `health_record.html` without query parameters shows fallback/demo values.
- Real band values appear only when the page is opened using the full NFC URL containing query parameters.
- History and profile data are browser-local. Different phones/browsers do not share history.
- Clearing browser site data resets the profile to `张三 / STM32U5A5-BAND-001` and removes local history.

## LPBAM Status

The attempted LPBAM I2C3 sensor demo has been removed from the main health-band project.

Reason:

- The main project is stable without LPBAM.
- LSM6DSO production/demo features now use `I2C1`.
- Low-power presentation points are covered by STOP2, RTC wake-up, display sleep, MAX30105 shutdown, and LSM6DSO motion wake-up.
- If LPBAM must be shown later, create a separate project or branch based on ST official `LPBAM_I2C_TransmitReceive`, then adapt it to LSM6DSO.

## Known Good Low-Power Story

For presentation, use these working points:

- Screen off disables `BLK`
- LVGL refresh pauses while screen is off
- MAX30105 shuts down while screen is off
- RTC can periodically wake the system
- LSM6DSO INT1 can wake on motion
- STOP0/STOP2 low-power transitions were tested

This is enough to demonstrate STM32U5 low-power design without relying on the unfinished LPBAM I2C demo.

Current main-project low-power configuration:

```c
#define PURE_STOP0_MEASURE_MODE 0U
#define LOW_POWER_SLEEP_IDLE 1U
#define LOW_POWER_STOP_MODE  2U
```

`LOW_POWER_STOP_MODE` now has explicit semantics: `0` uses ordinary WFI Sleep, `1` uses STOP0, and `2` uses STOP2. STOP2 is currently enabled after the screen turns off for lower-current testing. RTC, USER button, and LSM6DSO INT1 remain wake sources, and `SystemClock_Config()` restores the clocks after waking.

`PURE_STOP0_MEASURE_MODE` is disabled again after JP5 testing. Normal RTC 30-second wake, LSM6DSO PA1 motion wake, and STOP wake UART trace behavior are restored.

## Important Files

Main application:

- `Src/main.c`
- `Src/stm32u5xx_hal_msp.c`
- `Src/stm32u5xx_it.c`

User modules:

- `STM32CubeIDE/Application/User/gc9a01_display.c`
- `STM32CubeIDE/Application/User/lvgl_port.c`

- `STM32CubeIDE/Application/User/lsm6dso_app.*`
- `STM32CubeIDE/Application/User/max30105_app.*`
- `STM32CubeIDE/Application/User/nfc_health_app.*`
- `STM32CubeIDE/Application/User/dht11_app.*`
- `STM32CubeIDE/Application/User/health_data.*`
- `STM32CubeIDE/Application/User/wechat_pay_qr.*`

LVGL:

- `STM32CubeIDE/Middlewares/lvgl-9.2.2`
- `STM32CubeIDE/Application/User/lv_conf.h`
- `STM32CubeIDE/Application/User/lv_font_cn16.*`
- `STM32CubeIDE/Application/User/lv_font_cn16_extra.*`
- `STM32CubeIDE/Application/User/lv_font_cn20.*`
- `STM32CubeIDE/Application/User/lv_font_menu16.*`
- `STM32CubeIDE/Application/User/lv_font_menu20.*`

Web:

- `web/health_record.html`
- `Src/main.c`: `HEALTH_RECORD_WEB_URL`
- `STM32CubeIDE/Application/User/health_data.*`: NFC URL fields and SOS state

## Current Build State

Last known build passed with the Chinese function menu, seven functional pages, stopwatch, SOS mode, and current sensor features:

- `text`: about `586759`
- `data`: about `304`
- `bss`: about `164320`

Build command used:

```powershell
$env:Path='E:\STM32CubeIDE_2.1.1\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.win32_1.0.100.202602081740\tools\bin;' + $env:Path
mingw32-make -j8 all
```

The previous LPBAM/I2C3 code path has been removed from the main project.
The main LSM6DSO path remains on I2C1.

## Recommended Next Steps

Good next tasks:

1. Improve MAX30105 heart-rate stability with better state machine/filtering.
2. Add true USB/battery detection or battery measurement later if a GPIO sense circuit or ADC divider is added.
3. Improve UI polish and reduce redraw workload.
4. Add persistent storage for historical health records using internal Flash.
5. Make a separate LPBAM demo project for presentation if LPBAM must be shown.
6. Move `web/health_record.html` to a stable public static host so NFC no longer depends on the computer's DHCP address or a local Python server.

## Prompt For New Conversation

Use this in a new Codex conversation:

```text
Read PROJECT_HANDOFF.md first and continue from the current project state. Do not rebuild the project from scratch. LPBAM/I2C3 has been removed from the main project; keep the stable health-band path on LSM6DSO I2C1, the Chinese LVGL function menu, seven functional pages, stopwatch, SOS behavior, NFC health record, and current low-power flow.
```
