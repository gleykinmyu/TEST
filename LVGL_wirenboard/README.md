# LVGL Wiren Board teaching panel

Minimal ESP-IDF firmware for **Waveshare ESP32-S3-Touch-LCD-7** with **Modbus RTU** (Wiren Board RS-485). Host-side logic lives in `shared/` and is unit-tested on PC without ESP-IDF.

## Versions (pinned)

| Component | Version |
|-----------|---------|
| ESP-IDF | `>=5.5,<5.6` (PlatformIO `framework-espidf` ~3.50500.x; required by esp_lvgl_adapter) |
| LVGL | `^9.2` |
| esp_lvgl_adapter | `^0.5.2` (default hardware build) |
| esp_lvgl_port | `^2.4.0` (stub env only) |
| Waveshare LCD port | `components/waveshare_rgb_lcd_port/` — from vendor `09_lvgl_v9_demo` |

**Vendor reference** (not in git): clone [Waveshare ESP32-S3-Touch-LCD-7](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7) into `.vendor/ESP32-S3-Touch-LCD-7` at commit **`067da21`** (or match `examples/ESP-IDF/09_lvgl_v9_demo` when updating the port).

Default **`pio run`** targets real hardware (`waveshare_rgb_lcd_port` + `esp_lvgl_adapter`). For offline/CI without a panel: `pio run -e esp32s3_lcd7_stub` (`-DBSP_STUB=ON`, component `bsp_display_stub`).

## Wiring (RS-485)

From Waveshare `02_RS485_Test` (external UART → transceiver):

| Signal | GPIO |
|--------|------|
| TX | 16 |
| RX | 15 |
| UART | UART1 |
| Line | `APP_RS485_BAUD` from `main/app_config.h` or env `build_flags` (8N2). Production env **`esp32s3_lcd7_cache64`**: **115200**. Legacy **`esp32s3_lcd7`**: **9600** via `-DAPP_RS485_BAUD=9600`. |
| Slave ID | 17 (`main/app_config.h`) |

Override baud in `platformio.ini`, e.g. `build_flags = -DAPP_RS485_BAUD=38400` (supported: 9600, 38400, 115200).

**Wiren Board port:** 115200 8N2, slave 17; set `guard_interval_us` in the device template to about **350** @ 115200, **4000** @ 9600, **1050** @ 38400 (T3.5 @ 8N2). See `docs/modbus_rtu_baud.md`.

## Register map (PDU, 0-based)

### Holding

| Address | Description |
|---------|-------------|
| 0..5 | Button enabled `0/1` |
| 6..11 | Color index `0..7` (invalid FC06 rejected) |
| 32+32×i | Label i: 32 registers, UTF-8 one byte per register (low byte) |

### Input (FC04)

| Address | Description |
|---------|-------------|
| 0 | Map version = `1` |
| 1..2 | `BootId` u32, big-endian (high word @1) |
| 3..8 | Click counters u16 (wrap) for buttons 1..6 |

### Discrete inputs (FC02)

| Address | Channel | Description |
|---------|---------|-------------|
| 0..5 | `input_1`…`input_6` | `1` while enabled button is held (`pressed`), else `0` |

### Fast Modbus (broadcast `0xFD` + unicast `0x46`)

Vendor function `0x46`: `0x18` event config (per register type+address, priorities 0/1/2, bitmask response), `0x10` poll/ACK, `0x0F` restart at boot. Events: discrete `type=2` (FC02 addr, 1-byte data), input `type=4` (press_counter regs, u16 LE). Discrete changes come from UI press/release/PRESS_LOST and `enabled` changes; counters still on click.

### WB comm indicator (top bar)

Grey «Ожидание WB» until first addressed RTU request, green «Обмен с WB» for `kWbCommTimeoutMs` (3 s) after each valid slave-17 frame; red «Нет опроса WB» when idle. Fast Modbus broadcast does not refresh green.

## Build and flash (PlatformIO, recommended)

Open the repo root **`LVGL_wirenboard/`** in the IDE (`platformio.ini`, `CMakeLists.txt`, `idf_component.yml` next to `main/`).

1. Install [PlatformIO](https://platformio.org/) (VS Code / Cursor extension or `pip install platformio`).
2. Build / flash:

```bash
pio run -t upload          # default env esp32s3_lcd7_cache64 (RS-485 115200)
pio device monitor         # serial log (115200)
```

One-shot: `pio run -t upload -t monitor`

Custom board: `boards/waveshare_esp32s3_lcd7.json` (ESP32-S3, 8&nbsp;MB flash, `sdkconfig.defaults` for OPI PSRAM).

Set `upload_port` / `monitor_port` in `platformio.ini` if auto-detect picks the wrong USB interface on the 7″ panel.

`platformio.ini` uses **espressif32 @ ^9.0.0** and **framework-espidf ~3.50500** (ESP-IDF 5.5) — required by `esp_lvgl_adapter ^0.5.2`. Dependencies are declared in `main/idf_component.yml` (and mirrored in root `idf_component.yml`).

`platformio.ini` sets `src_dir = main` (ESP-IDF layout, not Arduino `src/`). Cyrillic UI font: component `panel_font` (`lv_font_panel_ui_20.c`, regenerate with `lv_font_conv` if you extend glyphs).

### ESP-IDF CLI (optional)

```bash
idf.py set-target esp32s3
idf.py build flash monitor
```

Requires ESP-IDF **5.5** (same tree as PlatformIO). On Windows with PIO only:

```powershell
$env:IDF_PATH = (Get-ChildItem C:\.platformio\packages\framework-espidf* | Sort-Object Name -Descending | Select -First 1).FullName
. "$env:IDF_PATH\export.ps1"
idf.py build
```

For the **Espressif VS Code extension**, point `idf.espIdfPath` at that `framework-espidf` folder (or install [ESP-IDF Tools Installer](https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/windows-setup.html) and match **5.5.x**).

### Verify vendor `09_lvgl_v9_demo` (optional)

```bash
git clone https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7.git .vendor/ESP32-S3-Touch-LCD-7
# commit 067da21 — examples/ESP-IDF/09_lvgl_v9_demo
pio run -d .vendor/ESP32-S3-Touch-LCD-7/examples/ESP-IDF/09_lvgl_v9_demo -e vendor_lvgl9
```

## Host unit tests

From repo root (needs `cmake` on PATH, or PlatformIO’s `tool-cmake`):

```bash
cmake -S shared -B shared/build -G Ninja -DCMAKE_MAKE_PROGRAM=<path-to-ninja> -DCMAKE_CXX_COMPILER=g++
cmake --build shared/build
ctest --test-dir shared/build --output-on-failure
```

Windows example with PIO tools:

```powershell
$cmake = "C:\.platformio\packages\tool-cmake\bin\cmake.exe"
$ctest = "C:\.platformio\packages\tool-cmake\bin\ctest.exe"
& $cmake -S shared -B shared/build -G Ninja "-DCMAKE_MAKE_PROGRAM=C:/.platformio/packages/tool-ninja/ninja.exe" "-DCMAKE_CXX_COMPILER=g++"
& $cmake --build shared/build
& $ctest --test-dir shared/build --output-on-failure
```

## Wiren Board template

1. Copy `wirenboard/templates/config-LVGLPanelTeaching.json` into wb-mqtt-serial templates (`press_counter`, `input_1`…`input_6` via FC02, `holding_multi` labels).
2. Optional rule: `wirenboard/rules/panel-example.js`.

## Modbus examples

**Block read counters (FC04, addresses 3..8):**

```
Slave 0x11, FC 0x04, start 3, qty 6
TX: 11 04 00 03 00 06 + CRC
```

**Read metadata block (FC04, 0..8) for bench:**

```
TX: 11 04 00 00 00 09 + CRC
```

**Write label button 1 (FC16 @32, 32 regs):** full 32-byte UTF-8 field; invalid UTF-8 rejected; tail cleared with `0x00`.

## BootId procedure

`BootId` is random per power-on (see `ButtonModel` constructor). After reboot, read input registers 1–2 (FC04). Compare to previous session to detect power cycle; counters are RAM-only unless persisted elsewhere.

## Bench procedure

### Pass 1 — 9600, slave 17

1. Flash firmware with `pio run -e esp32s3_lcd7` (or any env with `build_flags = -DAPP_RS485_BAUD=9600`), `kModbusSlaveId = 17`; match WB port to 9600 and `guard_interval_us` ≈ 4000. Connect RS-485 A/B and GND. Skip USB monitor during UI checks unless diag is enabled.
2. `wb-mqtt-serial` or modbus-cli: FC04 read 0..8 — map version `1`, BootId stable until reboot, counters `0`.
3. **Label scenario:** FC16 write label `TEST` on button 1 (partial or full FC16 @ reg 32). On panel confirm text becomes `OK` or `Кнопка` per template step; diag log shows `FC16` then correlated `LVGL label applied`.
4. FC02 `qty=1` @ input_1 and `qty=6` @ input_0 — bits set only while an **enabled** button is held; with `enabled_1=0` (FC06 holding reg 0 = 0) input_1 stays `0` even when pressed.
5. Tap enabled buttons — FC04 counters increment; FC02 mask in diag matches held enabled inputs.
6. FC06 color `>7` — exception; previous color kept.

### Pass 2 — 115200

1. Rebuild with `pio run -e esp32s3_lcd7_cache64` (default production: `APP_RS485_BAUD=115200`); WB `guard_interval_us` ≈ 350.
2. Repeat FC04/FC16/FC02 spot checks; confirm SUMMARY counters stay low.
3. **Fast Modbus** after RTU at 115200: enable `press_counter_*` events; confirm `0x0F` restart at boot, poll `0xFD/0x46/0x10` while tapping UI. Diag logs minimal records on vendor `0x46` frames (no logging inside `modbus_uart` loop).

### Other checks

- **Arbitration / inter-frame timing** on automatic RS-485 direction — scope or bus analyzer (not in CI).

## Verification on this machine (2026-12-06)

| Check | Result |
|-------|--------|
| Vendor `09_lvgl_v9_demo` (`pio run -e vendor_lvgl9` in `.vendor/…/09_lvgl_v9_demo`) | **pass** |
| `pio run` (hardware, `esp32s3_lcd7`) | **pass** → `.pio/build/esp32s3_lcd7/firmware.bin` |
| `pio run -e esp32s3_lcd7_cache64` (RS-485 115200, line 64) | **pass** |
| `pio run -e esp32s3_lcd7_stub` | **pass** |
| `ctest --test-dir shared/build --output-on-failure` | **pass** (1/1 `panel_tests`) |
| Standalone `idf.py` / Espressif Tools Installer | not installed; PIO `framework-espidf` 5.5 used |
| Flash + RTU / Fast Modbus on WB bench | **not run** (panel/WB not available in agent session) |

## UI

800×480, 3×2 grid, labels `Кнопка 1`..`6`, 8-color palette, disabled buttons at 40% opacity.

## Project layout

- `main/`, `components/`, `platformio.ini` — ESP-IDF / PlatformIO firmware
- `shared/` — portable model + Modbus + tests
- `wirenboard/` — template and example rule