# Дисплей и LVGL

Конфигурация зафиксирована в коде и `sdkconfig.esp32s3_lcd7_cache64` (перекрывает `sdkconfig.defaults` для env `esp32s3_lcd7_cache64`). Отдельных режимов диагностики framebuffer, overlay и BSP-stub в дереве **нет**.

## Аппарат и разрешение

- Панель **800×480**, RGB565, Waveshare ESP32-S3-Touch-LCD-7.
- Тач GT911 (I²C), вход через esp_lvgl_adapter.

## Параметры RGB / LVGL (production)

| Параметр | Значение | Где задано |
|----------|----------|------------|
| PCLK | **16 MHz** | `EXAMPLE_LCD_PIXEL_CLOCK_HZ` — `components/waveshare_rgb_lcd_port/waveshare_rgb_lcd_port.h` (override: `APP_LCD_PCLK_HZ`) |
| Bounce buffer | **10 строк** → `800×10` пикселей | `EXAMPLE_RGB_BOUNCE_LINES`, `EXAMPLE_RGB_BOUNCE_BUFFER_SIZE_PX` |
| Tear avoid | **TRIPLE_PARTIAL** (`ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_RGB`) | `main/common/board_driver.cpp` |
| Блокировка LVGL | `esp_lv_adapter_lock` / `unlock` | `main/common/ui/ui_task.cpp`, виджеты `button/`, `label/`, `led/` |
| Кэш данных | **32 KB**, линия **64 B** | `CONFIG_ESP32S3_DATA_CACHE_*` в `sdkconfig.esp32s3_lcd7_cache64` |
| Кэш инструкций | **16 KB** | `CONFIG_ESP32S3_INSTRUCTION_CACHE_16KB` |

При старте (tag **`board`**):

`Waveshare RGB LCD + esp_lv_adapter ready PCLK=<hz> Hz bounce_px=<pixels>`

## UI

- Раскладка экрана: классы `ui::TestScreen` / `ui::MechScreen` (`main/example_*/ui/`), `ui_task_start(screen, modbus)` (`main/common/ui/ui_task.cpp`); виджеты — `main/common/ui/{button,label,led}/`.
- Строка связи с WB — `main/common/ui/lvgl_comm_indicator.*` (высота `app_config::kCommBarHeight` = 30 px).
- Обновление LVGL: после записи holding/coils по Modbus (`WriteHook` → `panel::Modbus::notify_ui`) и после локальной `set_and_mark` + `notify_ui` из UI; `ui_task` берёт display-lock, `dirty().take()` на экране, `update()` виджетов (чтение регистров под `RegGuard` → общая mutex `reg_lock()` / `reg_unlock()`, LVGL после unlock). Таймаут `ui_config::kLvglSyncIntervalMs` (**300 ms**) — пробуждение и `CommIndicator`.

Эксперимент с другим PCLK: `-DAPP_LCD_PCLK_HZ=<Hz>` в `build_flags` env PlatformIO (см. комментарий в `waveshare_rgb_lcd_port.h`).