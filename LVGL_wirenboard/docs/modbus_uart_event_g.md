# Modbus UART event RX (variant G)

Experimental env **`esp32s3_lcd7_cache64_latency_g`**: same panel stack and Fast Modbus as **C**, but UART RX uses the ESP-IDF event queue instead of `uart_read_bytes` polling.

## Architecture: G vs poll (A/C) vs fast poll (B/D)

| Aspect | A / C (poll) | B / D (fast poll) | G (event) |
|--------|----------------|-------------------|-----------|
| RX loop | `uart_read(..., 50 ms)` + `vTaskDelay(1)` | `uart_read(..., 5 ms)`, no delay | `uart_wait_event`; read full `ev.size` in chunks (no 256 B cap per event); drain ring on `timeout_flag` |
| Event queue | Purged in diag path (`uart_consume_events`) | Not touched | **Owned** by `modbus_uart` task |
| Frame boundary | Accumulator + CRC | Same | `rx_timeout=3` char times + `timeout_flag` |
| HW OVF / buffer full | Poll drain | Poll drain | `uart_event_recover_rx()` + clear acc |
| Task priority | 5 | 5 | 5 |

Waveshare board uses auto-DE RS-485; no `uart_set_mode(RS485_HALF_DUPLEX)`.

UART tuning at init: `rx_full_threshold=1`, `rx_timeout=3`, `always_rx_timeout=true` (aligned with esp-modbus `MB_SERIAL_TOUT=3` / Wirenboard-style sniffer behavior). Queue flush + `xQueueReset` only at driver init and on FIFO/buffer overflow — not on normal frames.

**MIT-WB (WB-MGE):** reference behavior only; this firmware reimplements the event-driven RX path locally under `#if APP_MODBUS_UART_EVENT` without copying WB-MGE sources.

## Fast Modbus checks on the bench

With Wiren Board master and sporadic / FC **0x46** enabled (not variant F):

1. **0x46 / 0x18** — event config poll; expect stable replies, `fast46_config` in `latency` logs.
2. **0x46 / 0x10** — sporadic poll; `fast46_poll`, queue depth / dwell metrics.
3. **0x11 / 0x12** — press/release responses after touch; `touch_to_fast_notify`, `fast_notify`.
4. **Restart 0x0F** — sent once at `modbus_task::start`; master should recover event stream.

Master timeout context @ **115200** 8N2: wb-mqtt-serial `GetTimeoutForEvents` uses ~**9 arbitration windows** for server_id **17** → order of **~3 ms** RTU gap budget — compare `frame_to_complete` and `uart_read` percentiles on G vs C.

Also exercise FC02/04/06 for register path latency (`fc02`, `fc04`, `fc06`, `tx_write`).

## Bench: C vs G vs WB device

1. Flash **C**: `pio run -t upload -e esp32s3_lcd7_cache64_latency_c`
2. Flash **G**: `pio run -t upload -e esp32s3_lcd7_cache64_latency_g`
3. Optional reference: Wirenboard **WB-MGE** (or MIT-WB sniffer build) on same bus topology — compare only behavior/latency, not code.
4. Monitor 115200; collect `latency` summaries every 5 s under: idle bus, continuous master poll, burst button presses.
5. On **G**, confirm `uart_zero50` does **not** grow (no 50 ms poll); `fifo_ovf` / `buf_full` stay zero under load.

## Physical measurement

Scope or logic analyzer on RS-485 **A/B** (or isolated TX/RX after transceiver):

- Trigger on last RX byte of master request (or start of slave response).
- Measure **RX end → TX start** for FC06 color write and Fast **0x46** poll response.
- Repeat for env **C** and **G** at same master poll rate; note improvement on G if event path removes poll sleeps.

Document baud (**115200**), cable length, and termination.

## Build

```bash
pio run -e esp32s3_lcd7_cache64_latency_g
```

Do not combine `APP_MODBUS_UART_EVENT=1` with `APP_MODBUS_UART_FAST_POLL=1` in one env.