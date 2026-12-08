# Modbus / UI latency stage 2 (instrumentation)

Experimental builds use PlatformIO env suffixes `latency_a` … `latency_d` and **`latency_g`** (see `platformio.ini`).
Production default remains `esp32s3_lcd7_cache64` (115200 baud, no diag flags).

## Code-confirmed delay sources

| Source | Where | Typical scale |
|--------|--------|----------------|
| UART poll read timeout | `modbus_uart_task` poll path: `uart_read(..., 50)` when RX idle | up to **50 ms** per empty poll (metric `uart_read`, counter `uart_zero50`) |
| Modbus task yield | `vTaskDelay(1)` after each poll iteration (poll path only) | **1 ms** when event mode off |
| LVGL model sync period | `lvgl_ui_task`: `kLvglSyncIntervalMs` (**300 ms**) legacy loop, or wake on notify (variant C) | up to **300 ms** UI staleness without notify sync |
| LVGL adapter lock | `display_try_lock(100)` before sync | variable (`lvgl_lock_wait`, `lvgl_lock_fail`) |
| Frame assembly | RTU accumulator until CRC-valid length | `frame_to_complete` |
| Fast Modbus queue | dedup / in-flight / poll retries | `fast_notify`, `fast_queue_dwell`, `fast_q_max`, `fast_retries`, `dedup` |

RS-485 **T3.5** reference: `app_config::kModbusT35Us(baud)` (8N2, 11 bit-times per character).

## Variants

- **A** (`APP_LATENCY_DIAG=1`): periodic `latency` tag summary every 5 s in `lvgl_ui_task`.
- **B** (`APP_MODBUS_UART_FAST_POLL=1`): same `uart_read_bytes` as A, **5 ms** timeout (not 50), **no** `vTaskDelay(1)`, **does not** dequeue UART events (purging `UART_DATA` breaks PLC comm).
- **C** (`APP_LVGL_NOTIFY_SYNC=1`): poll like A (50 ms + 1 ms delay) + task notify for UI.
- **D**: `APP_MODBUS_UART_FAST_POLL` + `APP_LVGL_NOTIFY_SYNC` (lab only).
- **G** (`APP_MODBUS_UART_EVENT=1` + `APP_LVGL_NOTIFY_SYNC=1`): event-queue UART RX (`uart_task_event`), no `vTaskDelay` / 50 ms poll; Fast Modbus like C. Details: [modbus_uart_event_g.md](modbus_uart_event_g.md).

## Hypotheses to test on hardware

1. Empty-bus Modbus CPU time is dominated by 50 ms `uart_read` timeouts (A: high `uart_zero50`, `uart_read` p95 ≈ 50 ms).
2. Touch-to-master path improves with C (lower `touch_to_fast_notify` p95 vs A) without changing register map.
3. B reduces Modbus idle latency and `uart_zero50` at 115200; verify no `fifo_ovf` / `buf_full` under burst traffic.
4. Fast poll path: `fast46_poll` + `fast_queue_dwell` correlate with master poll interval.

## Bench procedure (UART / summary logs)

1. Flash env **A**: `pio run -t upload -e esp32s3_lcd7_cache64_latency_a`
2. Monitor 115200: `pio device monitor -e esp32s3_lcd7_cache64_latency_a`
3. Every **5 s** expect `latency` lines: per-metric `n/avg/min/p50/p95/p99/max` plus counter row.
4. Baseline: idle bus 30 s — note `uart_zero50` growth and `uart_read` percentiles.
5. Press/release buttons: watch `touch_to_fast_notify`, `fast_notify`, `fast_q_max`.
6. Run Wiren Board master polls (FC02/04/06/0x46): `fc02`/`fc04`/`fc06`/`fast46_poll`, `tx_write`.
7. Repeat with **B** or **C** envs; compare same fields (do not change PCLK/cache/LVGL cores).

Register map, fast queue algorithm, and `kLvglSyncIntervalMs` are unchanged in all variants.

## Вариант F

- PlatformIO env **`latency_f_espmodbus`**: esp-modbus slave вместо `modbus_uart_task`, те же `APP_LATENCY_DIAG=1` и `APP_LVGL_NOTIFY_SYNC=1`, что у C; Fast Modbus отключён.
- Подробности совместимости, Fast Modbus и процедура сравнения с C — [esp_modbus_feasibility.md](esp_modbus_feasibility.md).
- На мастере Wiren Board для F — шаблон **`wirenboard/templates/panel-template-std.json`** (без `sporadic` / FC 0x46).
- Сборка: `pio run -e latency_f_espmodbus` (прошивка — pass по отчёту исследования); проводной замер **RX end → TX start** на стенде ещё не снят.