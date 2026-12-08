# LVGL Wiren Board teaching panel

Minimal ESP-IDF firmware for **Waveshare ESP32-S3-Touch-LCD-7** with **Modbus RTU** (Wiren Board RS-485). Portable logic lives in `shared/` and is unit-tested on PC without ESP-IDF.

## Versions (pinned)

| Component | Version |
|-----------|---------|
| ESP-IDF | `>=5.5,<5.6` (PlatformIO `framework-espidf` ~3.50500.x) |
| LVGL | `^9.2` |
| esp_lvgl_adapter | `^0.5.2` |
| esp-modbus | `==2.1.4` (`main/idf_component.yml`) |
| Waveshare LCD port | `components/waveshare_rgb_lcd_port/` — vendor `09_lvgl_v9_demo` lineage |

**Vendor reference** (optional): [Waveshare ESP32-S3-Touch-LCD-7](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-7) commit **`067da21`** for `examples/ESP-IDF/09_lvgl_v9_demo`.

## Hardware and RS-485

| Item | Value |
|------|--------|
| Board | Waveshare ESP32-S3-Touch-LCD-7 (800×480 touch) |
| RS-485 UART | **UART1**, TX **GPIO 16**, RX **GPIO 15** (`main/app_config.h`; auto DE on Waveshare transceiver) |
| Line | **115200**, **8N2**, slave ID **17** |
| Modbus stack | esp-modbus — sole owner of UART1 (`main/modbus_esp_slave.cpp`) |

Override line speed: `build_flags = -DAPP_RS485_BAUD=<9600|38400|115200>` in a custom PlatformIO env; match Wiren Board port and `guard_interval_us` (see [docs/architecture.md](docs/architecture.md)).

## Register map

PDU addresses, FCs, and limits: **[docs/register_map.md](docs/register_map.md)**.

Brief summary: holding **0..5** enabled, **6..11** color (0..7), labels **32+32×i** (FC16, low byte per reg); input **0** map version, **1–2** BootId u32 BE, **3..8** press counters; discrete **0..5** = enabled ∧ held.

## Build and flash

Single production environment: **`esp32s3_lcd7_cache64`** (`default_envs` in `platformio.ini`).

```bash
pio run -e esp32s3_lcd7_cache64
pio run -t upload -e esp32s3_lcd7_cache64
pio device monitor          # 115200
```

One-shot: `pio run -t upload -t monitor -e esp32s3_lcd7_cache64`

Open the folder containing `platformio.ini`, `CMakeLists.txt`, and `main/` as the project root (`LVGL_wirenboard/`).

Board definition: `boards/waveshare_esp32s3_lcd7.json`. Display/cache profile: `sdkconfig.esp32s3_lcd7_cache64` (overrides `sdkconfig.defaults`). Set `upload_port` / `monitor_port` in `platformio.ini` if auto-detect picks the wrong USB interface.

Cyrillic UI font: component `panel_font` (`lv_font_panel_ui_20.c`).

### ESP-IDF CLI (optional)

Requires ESP-IDF **5.5** matching PlatformIO packages; `src_dir = main`, not Arduino layout.

## Host unit tests

CMake project in `shared/`; test executable **`panel_tests`**:

```bash
cmake -S shared -B shared/build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build shared/build
ctest --test-dir shared/build --output-on-failure
```

## USB logging

From `sdkconfig.esp32s3_lcd7_cache64`: **primary** console **UART0** @ 115200 (`CONFIG_ESP_CONSOLE_UART_DEFAULT`); **secondary** **USB Serial/JTAG** (`CONFIG_ESP_CONSOLE_SECONDARY_USB_SERIAL_JTAG`). Default log level **INFO**.

| When | Tag | Message (prefix / pattern) |
|------|-----|----------------------------|
| Boot | `app` | `LVGL Wiren Board teaching panel` |
| Display init | `board` | `Waveshare RGB LCD + esp_lv_adapter ready PCLK=… Hz bounce_px=…` |
| Modbus start | `esp_mb_slave` | `esp-modbus slave uid=17 UART1 115200 8N2 TX=16 RX=15 …` (полная строка — `ESP_LOGI` в `main/modbus_esp_slave.cpp`) |
| Every 5 s | `esp_mb_slave` | `heap int free=… min=… spiram free=… min=… rsp=… exc=… fc03=… (wire RX-end→TX-start not visible inside esp-modbus)` |
| Handler setup error | `esp_mb_slave` | `mbc_set_handler FC.. err=0x..` |

Top bar: grey «Ожидание WB» until first valid frame to slave 17, green «Обмен с WB» for 3 s after activity, red «Нет опроса WB» when idle (`app_config::kWbCommTimeoutMs`).

## Wiren Board setup

1. Device template: `wirenboard/templates/config-LVGLPanelTeaching.json` — `device_type` **LVGLPanelTeaching**, standard Modbus (`protocol: modbus`), `guard_interval_us`: **350** @ 115200.
2. Copy into wb-mqtt-serial templates path on the controller.
3. Port example in `wb-mqtt-serial.conf` (adjust `path` to your RS-485 device):

```json
{
  "ports": [
    {
      "path": "/dev/ttyRS485-1",
      "baud_rate": 115200,
      "parity": "N",
      "data_bits": 8,
      "stop_bits": 2,
      "devices": [
        {
          "name": "panel",
          "slave_id": 17,
          "device_type": "LVGLPanelTeaching"
        }
      ]
    }
  ]
}
```

4. Optional MQTT rule: `wirenboard/rules/panel-example.js` (reacts to `press_counter_1`, writes `color_1`).

## Documentation

| Doc | Topic |
|-----|--------|
| [docs/architecture.md](docs/architecture.md) | Components, data flow, RS-485 tuning |
| [docs/register_map.md](docs/register_map.md) | Modbus PDU |
| [docs/display.md](docs/display.md) | RGB/LVGL stable config, optional diag |

## UI

800×480, 3×2 grid, default labels «Кнопка 1»..«6», 8-color palette, disabled buttons at 40% opacity.

## Project layout

- `main/`, `components/`, `platformio.ini` — ESP-IDF / PlatformIO firmware
- `shared/` — `ButtonModel`, `ModbusRegisterServer`, host tests
- `wirenboard/` — WB template and example rule