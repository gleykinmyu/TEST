# Modbus RTU baud (stage 1)

## Where baud is set

| Layer | Location | Notes |
|-------|----------|--------|
| Firmware default | `main/app_config.h` | `APP_RS485_BAUD` (default **115200**), exposed as `app_config::kUartBaud` |
| PlatformIO env | `platformio.ini` | `esp32s3_lcd7_cache64`: `-DAPP_RS485_BAUD=115200`; `esp32s3_lcd7`: `-DAPP_RS485_BAUD=9600` (legacy line-32 cache) |
| UART init | `main/board_driver.cpp` | `uart_config.baud_rate = kUartBaud` only |

Framing in `modbus_uart_task.cpp` does **not** implement Modbus T3.5 inter-frame idle; byte/stream handling is unchanged across baud rates.

## Wiren Board `guard_interval_us`

wb-mqtt-serial uses `guard_interval_us` between RTU frames. Approximate T3.5 @ 8N2 (11 bits/char): `kModbusT35Us(baud) = (38_500_000 + baud - 1) / baud`.

| Baud | T3.5 (µs) | Suggested `guard_interval_us` |
|------|-----------|--------------------------------|
| 9600 | ~4010 | 4000 |
| 38400 | ~1003 | 1050 |
| 115200 | ~334 | **350** (template default; small margin over T3.5) |

Template: `wirenboard/templates/config-LVGLPanelTeaching.json` — **115200 8N2**, slave **17**, `guard_interval_us: 350` (115200 only; use ~4000 for bench @ 9600).

## Switching baud

Add to the env in `platformio.ini`:

```ini
build_flags = -DAPP_RS485_BAUD=9600
; or 38400, 115200
```

Rebuild and flash; match WB port speed and `guard_interval_us` to the table above.

## Limitations @ 115200

- Host `guard_interval_us` must be **≥ T3.5** (see table); too **small** risks back-to-back frames on a bus without firmware idle detection.
- A guard much **larger** than T3.5 only caps poll rate; it does not fix wiring/DE issues.
- Waveshare board uses **auto DE** on the RS-485 transceiver; arbitration timing still depends on wiring and master behavior.
- Firmware does not enforce inter-frame silence; rely on master + WB guard + transceiver turnaround.

## Tests

- Host logic: `cmake` + `ctest` in `shared/build` (unchanged by baud).
- Hardware smoke: `pio run -e esp32s3_lcd7_cache64`; bench procedure in `README.md` (pass 1 @ 9600 via env flag, pass 2 @ 115200 production env).