# Архитектура прошивки

Сборка: **PlatformIO** `esp32s3_lcd7_cache64`, плата **Waveshare ESP32-S3-Touch-LCD-7**, Modbus RTU — **esp-modbus 2.1.4** (`main/idf_component.yml`).

## Компоненты

| Слой | Каталог / модуль | Назначение |
|------|------------------|------------|
| UI | `main/widgets/button.*`, `main/lvgl_comm_indicator.*` | Кнопки 3×2, индикатор опроса WB |
| LVGL 9 | managed `espressif/esp_lvgl_adapter` | RGB, тач, `esp_lv_adapter_lock` |
| Панель | `components/waveshare_rgb_lcd_port/` | RGB LCD + GT911 |
| Шрифт | `components/panel_font/` | `lv_font_panel_ui_20` |
| Общая логика | `shared/` + `components/panel_shared/` | `Registers` (SoA), `modbus_rules`, UTF-8 метки, `wb_master_activity`; тесты на ПК |
| Modbus | `main/modbus_device.*` | `mbc_slave_create_serial`, 3 дескриптора областей, обёртки FC02/03/04/06/16; **FC23** удалён из таблицы handlers (`mbc_delete_handler`) |
| Приложение | `main/app_main.cpp` | `display_init`, `modbus_device::start`, `lvgl_ui_task` |

Память регистров — единая структура `panel::Registers` (`shared/include/registers.h`): `HoldingRegs`, `InputRegs`, байт дискретов + guard; смещения полей зафиксированы `static_assert` / `offsetof`.

## Поток данных

```mermaid
flowchart TB
  subgraph host [Wiren Board]
    WB[wb-mqtt-serial master]
  end
  subgraph esp [ESP32-S3]
    MB[esp-modbus slave]
    W[panel_wrap_fc*]
    R[panel::Registers]
    E[mb_event_task]
    UI[lvgl_ui_task core 1 pri 4]
    B[Button x6]
    ADP[esp_lvgl_adapter core 1]
    C[CommIndicator]
    T[GT911 touch]
  end
  WB -->|UART1 115200 8N2 id 17| MB
  MB --> W --> R
  W -->|uid=17| A[wb_master_activity_note]
  MB -->|register events| E
  W -->|holding_dirty_bits xTaskNotify eSetBits| UI
  E -->|drain queue only| E
  T --> ADP
  UI -->|lock| B
  UI --> C
  B --> R
  ADP --> LCD[RGB 800x480]
```

1. **Master → регистры:** esp-modbus принимает кадр. Обёртки вызывают `modbus_rules` (pre-check / нормализация FC06 enabled / разворот FC16 метки), затем стандартный handler стека. Запросы к slave **17** отмечают активность WB; **broadcast (uid 0)** — тихий отказ без записи.
2. **Запись holding → UI:** после успешного стандартного handler обёртки FC06/FC16 вызывают `panel::holding_dirty_bits(offset, count)` и `xTaskNotify(eSetBits)` в `lvgl_ui_task`. Сравнения со старыми значениями нет — бит dirty всегда выставляется (повторная запись того же значения снова перерисует только это свойство). Цикл UI: `xTaskNotifyWait` (таймаут `kLvglSyncIntervalMs` = 300 ms, в т.ч. для `CommIndicator::sync_state` не чаще 300 ms), затем `Button::apply(dirty)` — читает под `std::lock_guard lock(modbus_device::reg_mutex)` только свойства с выставленными битами (`kDirtyEnabled` 0..5, `kDirtyColor` 8..13, `kDirtyLabel` 16..21) и обновляет LVGL. После `create()` — `apply(kDirtyAll)`.
3. **Тач → master:** нажатие выставляет бит discrete (если enabled); отпускание сбрасывает; клик увеличивает `click_count` в input registers. Master читает FC02 и FC04.

## Задачи и ядра

| Задача / сервис | Core | Примечание |
|-----------------|------|------------|
| `lvgl_ui_task` | 1 | priority **4** |
| `esp_lvgl_adapter` worker | 1 | `task_core_id = 1` (`board_driver.cpp`) |
| `mb_events` | 0 | priority **5**, только слив очереди `mbc_slave_get_param_info` (отключить нельзя: переполнение блокирует задачу Modbus) |
| esp-modbus slave | — | внутренняя задача стека; UART1 в `modbus_device::start` |

Синхронизация с регистрами: `std::lock_guard` над `modbus_device::reg_mutex` (BasicLockable-адаптер `mbc_slave_lock` / `mbc_slave_unlock`).

## RS-485 и WB

| Параметр | Значение |
|----------|----------|
| Baud | `APP_RS485_BAUD=115200` → `app_config::kUartBaud` |
| Формат | 8N2 |
| Slave ID | **17** |
| GPIO | TX **16**, RX **15**, UART **1** |
| Переопределение baud | `build_flags = -DAPP_RS485_BAUD=...` |

`guard_interval_us` в шаблоне WB: **350** @ 115200. Оценка T3.5: `app_config::kModbusT35Us(baud)`.

## Как добавить новый LVGL-компонент

1. **Память:** расширить `HoldingRegs` / `InputRegs` в `registers.h` — только в свободном/`reserved` пространстве, **не сдвигая** существующие PDU-адреса; добавить `static_assert` на `offsetof` и `kHoldingRegCount` / `kInputRegCount`.
2. **Карта:** константы PDU в `modbus_map.h`; при необходимости — новая группа dirty-битов (`kDirty*` с шагом 8 на свойство, до 8 кнопок на группу). Функция `holding_dirty_bits()` в `modbus_rules.cpp` должна маппить диапазон holding на эти биты; обёртка FC06/FC16 после успешной записи вызывает `notify_ui(holding_dirty_bits(...))`.
3. **Виджет:** `main/widgets/<имя>.{hpp,cpp}` с `(panel::Registers&, index)`, методы `create()` / `apply(uint32_t dirty)`; кэша отображения нет — в `apply` читать только поля, чьи биты есть в `dirty`, под `std::lock_guard lock(modbus_device::reg_mutex)`; тач/клики — там же.
4. **Сборка UI:** экземпляры в `lvgl_ui_task`, после `create()` — `apply(kDirtyAll)`; в цикле — `apply(dirty)` из уведомления (биты накапливаются в `xTaskNotifyWait`).
5. Движок протокола (**esp-modbus**) не меняется — только дескриптор области и обёртки при новых FC.

## Удалённый legacy-код

Собственный Modbus-движок (`modbus_register_server`, `modbus_rtu`), `ButtonModel`, `modbus_esp_slave`, `lvgl_button_view`, `ui_sync_*`, диагностика дисплея (`display_diag`, `framebuffer_trace`, `BSP_STUB`), — вынесены; актуальны `registers` + `modbus_device` + `widgets/button`.

## См. также

- [register_map.md](register_map.md) — PDU и исключения
- [display.md](display.md) — RGB/LVGL
- [hw_test_plan.md](hw_test_plan.md) — проверка на железе с WB
- [../README.md](../README.md) — сборка