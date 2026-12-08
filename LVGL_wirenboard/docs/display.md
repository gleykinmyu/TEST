# Дисплей и LVGL

Производственная конфигурация зафиксирована в коде и `sdkconfig.esp32s3_lcd7_cache64` (файл **перекрывает** `sdkconfig.defaults` для env `esp32s3_lcd7_cache64`). Менять параметры ниже для «стабильного» релиза не требуется — только документирование.

## Аппарат и разрешение

- Панель **800×480**, RGB565, Waveshare ESP32-S3-Touch-LCD-7.
- Тач GT911 (I²C), вход через esp_lvgl_adapter.

## Параметры RGB / LVGL (production)

| Параметр | Значение | Где задано |
|----------|----------|------------|
| PCLK | **16 MHz** | `EXAMPLE_LCD_PIXEL_CLOCK_HZ` — `components/waveshare_rgb_lcd_port/waveshare_rgb_lcd_port.h` (override: макрос `APP_LCD_PCLK_HZ`) |
| Bounce buffer | **10 строк** → `800×10` **пикселей** | `EXAMPLE_RGB_BOUNCE_LINES`, `EXAMPLE_RGB_BOUNCE_BUFFER_SIZE_PX` |
| Tear avoid | **TRIPLE_PARTIAL** (`ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_RGB`) | `main/board_driver.cpp` |
| Блокировка LVGL | `esp_lv_adapter_lock` / `unlock` | `main/app_main.cpp` |
| Кэш данных | **32 KB**, линия **64 B** | `CONFIG_ESP32S3_DATA_CACHE_*` в `sdkconfig.esp32s3_lcd7_cache64` |
| Кэш инструкций | **16 KB** | `CONFIG_ESP32S3_INSTRUCTION_CACHE_16KB` |

При старте дисплея в лог (tag **`board`**):

`Waveshare RGB LCD + esp_lv_adapter ready PCLK=<hz> Hz bounce_px=<pixels>`

## Опциональная диагностика (выключена в production)

В релизной сборке макрос **`APP_DISPLAY_DIAG`** не определён: статистика framebuffer, overlay и локальный bench цвета не активны. Код и компонент `components/framebuffer_trace/` остаются в дереве, но трассировка — под `#if APP_DISPLAY_DIAG`.

### Как включить (локально, без готового env)

Готового имени окружения в `platformio.ini` **нет** — нужна пользовательская env, например:

```ini
[env:esp32s3_lcd7_cache64_diag]
extends = env:esp32s3_lcd7_cache64
build_flags =
    ${env:esp32s3_lcd7_cache64.build_flags}
    -DAPP_DISPLAY_DIAG=1
board_build.cmake_extra_args = -DAPP_DISPLAY_DIAG=1
board_build.sdkconfig_defaults =
    sdkconfig.defaults
    sdkconfig.display_diag.defaults
```

Заметки:

- **`board_build.cmake_extra_args`** нужен, чтобы `CMakeLists.txt` и `main/CMakeLists.txt` увидели `APP_DISPLAY_DIAG` (одних `build_flags` для `if(DEFINED APP_DISPLAY_DIAG)` недостаточно).
- Доп. Kconfig для FPS LVGL: `sdkconfig.display_diag.defaults` (`CONFIG_ESP_LVGL_ADAPTER_ENABLE_FPS_STATS=y`).
- Другой PCLK для эксперимента: `-DAPP_LCD_PCLK_HZ=12000000` в `build_flags` **и** `-DAPP_LCD_PCLK_HZ=12000000` в `cmake_extra_args`.
- Вариант VSYNC RGB restart: второй файл `sdkconfig.display_diag_vsync.defaults` (`CONFIG_LCD_RGB_RESTART_IN_VSYNC=y`) — только для экспериментов; на этой панели часто нестабилен.
- Локальный bench смены цвета кнопки 0 каждые 4 s: по умолчанию включён при `APP_DISPLAY_DIAG=1`; отключить: `-DAPP_DISPLAY_LOCAL_COLOR_BENCH=0`.
- **`BSP_STUB=ON`** (cmake) — вывод через `bsp_display_stub` без физической панели; tear/RGB-диагностика не применима.

### Логи при `APP_DISPLAY_DIAG=1`

- Каждые **~2 s**, tag **`display_diag`**: сводка `fb_trace` и счётчики UI (`ui vsync=… refr=…`).
- При инициализации: `display diag: LV_EVENT_REFR_READY hook` (tag **`board`**).

Смысл сигналов трассировки (кратко): `no_next` — адаптер не дал следующий буфер; `rewrite_suspect` — подозрение на запись в занятый FB; `bounce_done` — завершение DMA bounce-кадра. Подробности реализации — `components/framebuffer_trace/`, `main/display_diag.cpp`, `main/ui_trace.*`.