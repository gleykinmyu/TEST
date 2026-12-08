# Архитектура прошивки

Одна производственная сборка: **PlatformIO** `esp32s3_lcd7_cache64`, плата **Waveshare ESP32-S3-Touch-LCD-7**, Modbus RTU через **esp-modbus 2.1.4** (`main/idf_component.yml`).

## Компоненты

| Слой | Каталог / модуль | Назначение |
|------|------------------|------------|
| UI | `main/lvgl_button_view.*`, `main/lvgl_comm_indicator.*` | Сетка 3×2, палитра 8 цветов, строка связи с WB |
| LVGL 9 | managed `espressif/esp_lvgl_adapter` | RGB-дисплей, тач, `esp_lv_adapter_lock` |
| Панель | `components/waveshare_rgb_lcd_port/` | Инициализация RGB LCD + GT911 |
| Модель | `shared/` (`ButtonModel`, `ModbusRegisterServer`) | Состояние кнопок + карта регистров (тесты на ПК) |
| Modbus | `main/modbus_esp_slave.cpp` | RTU slave на **UART1** (единственный владелец порта) |
| Синхронизация UI | `main/ui_sync_notify.*` | Запись регистров / тач → `ui_generation` → `xTaskNotifyGive` → `lvgl_ui_task` |

## Поток данных

```mermaid
flowchart TB
  subgraph host [Wiren Board]
    WB[wb-mqtt-serial master]
  end
  subgraph esp [ESP32-S3]
    MB[esp-modbus RTU slave task]
    H[panel_mbs_fc_handler]
    S[ModbusRegisterServer]
    M[ButtonModel]
    UI[lvgl_ui_task core 1 pri 4]
    ADP[esp_lvgl_adapter LVGL worker core 1]
    V[LvglButtonView]
    T[GT911 touch → LVGL input]
  end
  WB -->|UART1 115200 8N2 id 17| MB
  MB --> H --> S --> M
  M -->|mark_ui_dirty / bump_ui_generation| N[ui_sync_notify_generation_changed]
  N --> UI
  T --> ADP
  UI -->|esp_lv_adapter_lock| V
  V --> M
  ADP -->|отрисовка| LCD[RGB 800×480]
```

1. **Master → регистры:** esp-modbus принимает кадр; `panel_mbs_fc_handler` разбирает PDU и вызывает `ModbusRegisterServer::process` (FC **02 / 03 / 04 / 06 / 16**). Успешная запись к slave **17** обновляет `wb_master_activity` (индикатор «Обмен с WB»).
2. **Модель → экран:** изменения цвета, метки, `enabled` увеличивают `ui_generation` и будят `lvgl_ui_task`. Задача под `esp_lv_adapter_lock` вызывает `LvglButtonView::sync_from_model()`; периодический таймаут уведомления — `app_config::kLvglSyncIntervalMs` (300 ms).
3. **Тач → master:** нажатия обрабатываются LVGL; `ButtonModel` выставляет `pressed` и счётчики кликов; master читает **дискретные входы** (FC02) и **press_counter** (FC04).

## Задачи и ядра (проверяемое в коде)

| Задача / сервис | Core | Приоритет / примечание |
|-----------------|------|-------------------------|
| `lvgl_ui_task` | 1 | FreeRTOS priority **4** (`main/app_main.cpp`) |
| `esp_lvgl_adapter` worker | 1 | `adapter_config.task_core_id = 1` (`main/board_driver.cpp`) |
| esp-modbus slave | — | Внутренняя задача стека esp-modbus; UART1 настраивается в `modbus_esp_slave::start` |

## RS-485: скорость и WB

| Параметр | Значение |
|----------|----------|
| Прошивка по умолчанию | `APP_RS485_BAUD=115200` в `platformio.ini` → `app_config::kUartBaud` |
| Формат | 8N2 (`main/app_config.h`) |
| Slave ID | **17** |
| GPIO | TX **16**, RX **15**, UART **1** |
| Переопределение baud | `build_flags = -DAPP_RS485_BAUD=<9600\|38400\|115200>` и пересборка; порт WB должен совпадать |

`guard_interval_us` в шаблоне WB (`wirenboard/templates/config-LVGLPanelTeaching.json`): **350** @ 115200. Оценка T3.5 @ 8N2: `app_config::kModbusT35Us(baud) = (38_500_000 + baud - 1) / baud` (микросекунды). Ориентиры: **~4000** @ 9600, **~1050** @ 38400, **~350** @ 115200. Прошивка не реализует собственный детектор межкадровой паузы Modbus — интервал задаёт master и WB.

## Удалено в cleanup

В git до коммита cleanup остались только в истории: experiment envs `latency_*`, собственный UART/Modbus (`UART_EVENT`, `FAST_POLL`, `NOTIFY_SYNC`), форк `esp-modbus-wb`, Fast Modbus (`0x46`, broadcast `0xFD`, sporadic), шаблоны `panel-template*.json`; в рабочем дереве — один env `esp32s3_lcd7_cache64` и esp-modbus 2.1.4.

## См. также

- [register_map.md](register_map.md) — адреса PDU
- [display.md](display.md) — дисплей и опциональная диагностика
- [../README.md](../README.md) — сборка, WB, логи