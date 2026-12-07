# Bench: framebuffer / RGB jitter (diag firmware)

Production `esp32s3_lcd7` is unchanged. Use diag envs only.

## Environments

| Env | Purpose |
|-----|---------|
| `esp32s3_lcd7_display_diag` | Trace + edge markers + **local color** @ **16 MHz** (production PCLK) |
| `esp32s3_lcd7_display_diag_pclk12` | Same, **PCLK 12 MHz** — often more stable for UI updates on the bench |
| `esp32s3_lcd7_display_diag_vsync` | **Experimental** `CONFIG_LCD_RGB_RESTART_IN_VSYNC` — см. ниже |

```bash
pio run -e esp32s3_lcd7_display_diag -t upload
pio device monitor
```

Build **one env at a time**. After pull or смены `sdkconfig.*.defaults`, при странном поведении:

```bash
pio run -e esp32s3_lcd7_display_diag -t fullclean
pio run -e esp32s3_lcd7_display_diag -t upload
```

Проверка прошивки в UART при старте: `board: … PCLK=16000000` или `12000000`.

## Наблюдения на стенде (заполнить)

| Сборка | Смена цвета кнопки 0 | Сдвиг кадра | Комментарий |
|--------|----------------------|-------------|-------------|
| diag @ 16 MHz | | | |
| pclk12 | норм, одновременно | | |
| vsync | | белый экран | не использовать как основной тест |

### Если «diag @ 16 MHz — ничего не меняется»

1. Смотрите монитор: растёт ли `last_local_color_us`, есть ли `SyncColorApplied` в trace.
2. Если в логе цвет меняется, а на экране нет — RGB/adapter на 16 MHz не успевает (смотрите `no_next`, `rewrite_suspect`).
3. Для **функционального** локального теста используйте `esp32s3_lcd7_display_diag_pclk12`; счётчики FB сравнивайте с Modbus на **той же** прошивке.
4. Локальный bench вызывает `sync_from_model` **под** `esp_lv_adapter_lock` (после фикса в `app_main.cpp`).

### Если «vsync — белый экран»

`RESTART_IN_VSYNC` + RGB bounce + `TRIPLE_PARTIAL` на этой панели часто даёт белый/пустой кадр — это **не** рабочий вариант для бенча, только эксперимент «recovery».

Убедитесь, что в `sdkconfig.esp32s3_lcd7_display_diag_vsync` есть строка `CONFIG_LCD_RGB_RESTART_IN_VSYNC=y`. Файлы `sdkconfig.esp32s3_lcd7_*` в корне **перекрывают** `board_build.sdkconfig_defaults` до fullclean.

**Вывод по vsync:** если сдвиги те же, а глюк короче только при комбинации pclk12+vsync — это сокращение восстановления, не устранение причины.

## Trace (no printf in flush/ISR)

| Signal | Source | Meaning |
|--------|--------|---------|
| `blit` / `last_blit_fb` | `lvgl_bridge_v9` last partial flush | LVGL submitted full frame to RGB (`draw_fb`) |
| `no_next` | adapter `wait_free_buf` failed | **!next** path: `flush_ready` without pipeline swap |
| `rewrite_suspect` | `fb_trace` | Compose/write to FB id still in `busy_mask` |
| `adapter_rel` | `display_bridge_pipeline_release_buf_isr` | Adapter returned a **busy** buffer to empty pool (VSYNC ISR) |
| `bounce_done` | IDF `on_bounce_frame_finish` | DMA finished reading **one panel FB** via bounce (not underrun) |

**VSYNC** (`ui vsync=…`) does **not** prove FB safe for LVGL.

Disable local auto-color for Modbus-only: `-DAPP_DISPLAY_LOCAL_COLOR_BENCH=0`.

## Scenarios

| ID | Setup | Pass criteria |
|----|--------|----------------|
| **L** | RS-485 **off**, local color every 4 s | Shift? `no_next` / `rewrite_suspect` |
| **M** | FC06 same as local test | Same counters as L? |
| **R** | FC02/04 poll, static UI | Shift without color sync → EMI/power |

### Correlation table

| Scenario | Raster shift? | `no_next` at shift? | `rewrite_suspect`? | `adapter_rel` before blit? |
|----------|---------------|---------------------|--------------------|---------------------------|
| L @ pclk12 | | | | |
| L @ 16 MHz | | | | |
| M | | | | |
| R | | | | |

## Interpretation

- **L/M** + `rewrite_suspect` or `no_next` → adapter/PSRAM/partial (not Modbus).
- **R** only → RS-485 / supply / RGB analog.
- Shift **without** `no_next` / `rewrite_suspect` @ 16 MHz → try **pclk12** to see if bandwidth; production fix separate from bench.

Serial every 2 s: `display_diag: fb blit=… no_next=… rewrite_suspect=…`.