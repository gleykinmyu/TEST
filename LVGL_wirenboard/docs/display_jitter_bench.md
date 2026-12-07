# Bench: framebuffer / RGB jitter (diag firmware)

Production `esp32s3_lcd7` is unchanged. Use diag envs only.

## Environments

| Env | Purpose |
|-----|---------|
| `esp32s3_lcd7_display_diag` | Trace + edge markers + **local color** (RS-485 may be disconnected) |
| `esp32s3_lcd7_display_diag_pclk12` | Hypothesis B: **PCLK 12 MHz** only |
| `esp32s3_lcd7_display_diag_vsync` | **CONFIG_LCD_RGB_RESTART_IN_VSYNC** only |

```bash
pio run -e esp32s3_lcd7_display_diag -t upload
pio device monitor
```

Build **one env at a time** (parallel PIO jobs corrupt `managed_components` on Windows).

## Trace (no printf in flush/ISR)

| Signal | Source | Meaning |
|--------|--------|---------|
| `blit` / `last_blit_fb` | `lvgl_bridge_v9` last partial flush | LVGL submitted full frame to RGB (`draw_fb`) |
| `no_next` | adapter `wait_free_buf` failed | **!next** path: `flush_ready` without pipeline swap |
| `rewrite_suspect` | `fb_trace` | Compose/write to FB id still in `busy_mask` |
| `adapter_rel` | `display_bridge_pipeline_release_buf_isr` | Adapter returned a **busy** buffer to empty pool (VSYNC ISR) |
| `bounce_done` | IDF `on_bounce_frame_finish` | DMA finished reading **one panel FB** via bounce (not underrun) |

**VSYNC** (`vsync` in log) does **not** prove FB safe for LVGL — it only aligns with adapter pool release.

Disable local auto-color when testing Modbus-only:

`build_flags = -DAPP_DISPLAY_LOCAL_COLOR_BENCH=0` on a copy of the diag env.

## Scenarios (fill observation table on bench)

| ID | Setup | Pass criteria |
|----|--------|----------------|
| **L** | RS-485 **physically off**, wait for local color every 4 s | Visible shift? Note `rewrite_suspect`, `no_next` |
| **M** | Same FC06 color on button 1 as local test | Shift correlates with same counters? |
| **R** | FC02/FC04 poll only, static UI, no touch | Shift without `SyncColorApplied` → EMI/power |

### Correlation table (panel)

| Scenario | Raster shift? | `no_next` increments at shift? | `rewrite_suspect` at shift? | `adapter_rel` before next blit? |
|----------|---------------|------------------------------|----------------------------|--------------------------------|
| L | | | | |
| M | | | | |
| R | | | | |
| M + pclk12 | | | | |
| M + vsync | | shorter only? | | |

If **vsync** build only shortens glitch → **recovery**, not root-cause fix.

## Interpretation

- **L and M** with `rewrite_suspect` or `no_next` → adapter/PSRAM/partial path (not Modbus).
- **R** only → RS-485 / supply / RGB analog.
- Shift **without** `no_next` / `rewrite_suspect` → try **pclk12**, then EMI; **TRIPLE_FULL** is a separate experiment.

Serial every 2 s: tag `display_diag` lines with `fb blit=… no_next=… rewrite_suspect=…`.