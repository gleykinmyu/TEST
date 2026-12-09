# Архитектура прошивки

Сборка: **PlatformIO** (`esp32s3_lcd7_cache64` → `example_test`, `esp32s3_lcd7_mech` → `example_mech`), плата **Waveshare ESP32-S3-Touch-LCD-7**, Modbus RTU — **esp-modbus 2.1.4** (`main/idf_component.yml`).

## Компоненты

| Слой | Каталог / модуль | Назначение |
|------|------------------|------------|
| UI | `main/common/ui/{button,label,led}.*`, `lvgl_comm_indicator.*`, `palette.h` | Виджеты LVGL; чтение через `ButtonView` / `LabelView` / `LedView` и dirty-маски |
| LVGL 9 | managed `espressif/esp_lvgl_adapter` | RGB, тач, `esp_lv_adapter_lock` |
| Панель | `components/waveshare_rgb_lcd_port/` | RGB LCD + GT911 |
| Шрифт | `components/panel_font/` | `lv_font_panel_ui_20` |
| Регистры | `main/common/mb/{register_map,banks,reg_format,reg_lock,utf8_label}.*` | `RegisterMap`, банки SoA, сегменты Flag/ColorIndex/Text/Reserved, `reg_mutex` |
| Modbus slave | `main/common/mb/modbus_slave.*` | `mbc_slave_create_serial`, дескрипторы по областям карты, обёртки FC02/03/04/06/16; **FC23** удалён (`mbc_delete_handler`) |
| Дисплей / UART | `main/common/board_driver.*` | `display_init`, константы GPIO RS-485 |
| Пример | `main/example_test/` или `main/example_mech/` | `app_main.cpp`, `app_config.h`, `mb/*_regs.*` — карта, раскладка UI, `modbus_slave::start` |

Зависимости: **`common/ui` → `common/mb`** (UI не тянет esp-modbus напрямую, кроме `reg_mutex` / уведомления через `modbus_slave.hpp`).

## Банки регистров (SoA)

| Банк | Holding | Input | Discrete |
|------|---------|-------|----------|
| `ButtonBank<N>` | `enabled[N]`, `color[N]`, `label[N][32]` | `click_count[N]` | `pressed`: хранение `bits/8+2` Б, в дескрипторе `(N+7)/8` Б |
| `LabelBank<N>` | `color[N]`, `text[N][32]` | — | — |
| `LedBank<N>` | `color[N]`, `state[N]` | — | — |

Одна **область** esp-modbus на банк и тип регистров → один `mbc_slave_set_descriptor`. **N ≤ 32**. Банки и статические структуры карты примера должны иметь **статическое время жизни** (указатели в дескрипторах).

`RegisterMap`: до **8** областей на тип (holding/input/discrete), проверка пересечений (discrete — по байтовому покрытию esp-modbus), граница адресов **65536**. Политика PDU — в `register_map.cpp` (см. [register_map.md](register_map.md)).

## Поток данных

```mermaid
flowchart TB
  subgraph host [Wiren Board]
    WB[wb-mqtt-serial master]
  end
  subgraph esp [ESP32-S3]
    MB[esp-modbus slave]
    W[panel_wrap_fc*]
    M[panel::RegisterMap]
    E[mb_event_task]
    UI[lvgl_ui_task core 1 pri 4]
    ADP[esp_lvgl_adapter core 1]
    C[CommIndicator]
    T[GT911 touch]
  end
  WB -->|UART1 115200 8N2 id 17| MB
  MB --> W --> M
  W -->|uid=17| A[wb_master_activity_note]
  MB -->|register events| E
  W -->|commit_write dirty + notify_ui| UI
  E -->|drain queue only| E
  T --> ADP
  UI -->|display lock then apply| Widgets
  UI --> C
  ADP --> LCD[RGB 800x480]
```

1. **Master → регистры:** esp-modbus принимает кадр. Обёртки вызывают `RegisterMap::prepare_write_*`, стандартный handler стека, затем `commit_write`. Запросы к slave **17** отмечают активность WB; **broadcast (uid 0)** — тихий отказ без записи (как раньше).
2. **Запись holding → UI:** после успешной записи `commit_write` делает `fetch_or` в dirty-маски сегмента (бит = индекс компонента), вызывает хук сегмента (для **Enabled**: сброс **Pressed** вне лока std-обработчика, под `reg_mutex`), затем `modbus_slave::notify_ui()` (`xTaskNotify`). **LVGL не вызывается под `reg_mutex`.**
3. **Цикл UI:** при `any(dirty)` — `esp_lv_adapter_lock`, затем `take()` (exchange) по банкам и `Button::apply` / `Label::apply` / `Led::apply`; при неудаче display-lock маски не снимаются, self-notify. Таймаут `kLvglSyncIntervalMs` (**300 ms**) — пробуждение и `CommIndicator`. Очередь событий esp-modbus **только дренируется** в `mb_events`; источник UI-уведомлений — обёртки FC06/FC16.
4. **Тач → master:** press/release/click через `ButtonView`; discrete и `click_count` обновляются под `reg_mutex`.

## Задачи и ядра

| Задача / сервис | Core | Примечание |
|-----------------|------|------------|
| `lvgl_ui_task` | 1 | priority **4** |
| `esp_lvgl_adapter` worker | 1 | `task_core_id = 1` (`board_driver.cpp`) |
| `mb_events` | 0 | priority **5**, только слив очереди `mbc_slave_get_param_info` |
| esp-modbus slave | — | внутренняя задача стека; UART1 в `modbus_slave::start` |

Синхронизация регистров: `panel::reg_mutex` (`reg_lock.h`), BasicLockable для `mbc_slave_lock` / `mbc_slave_unlock`.

## RS-485 и WB

| Параметр | Значение |
|----------|----------|
| Baud | `APP_RS485_BAUD=115200` → `app_config::kUartBaud` (в каждом `example_*/app_config.h`) |
| Формат | 8N2 |
| Slave ID | **17** |
| GPIO | TX **16**, RX **15**, UART **1** (`board_driver.hpp`) |
| Переопределение baud | `build_flags = -DAPP_RS485_BAUD=...` |

`guard_interval_us` в шаблоне WB: **350** @ 115200. T3.5: `app_config::kModbusT35Us(baud)`.

## Как создать новый пример

1. Каталог `main/example_X/`: `app_main.cpp`, `app_config.h`, `mb/X_regs.{h,cpp}`.
2. В `X_regs`: статические банки / области, `X_regs_init(boot_id)`, `X_regs_build_map(RegisterMap&)` — `add_holding` / `add_input` / `add_discrete` или `ButtonBank::add_to` / `LabelBank::add_to` / `LedBank::add_to` с базовыми PDU-адресами.
3. В `app_main`: `board::display_init()`, сборка `RegisterMap`, `modbus_slave::start(cfg, map)`, `modbus_slave::set_ui_task`, виджеты `Button` / `Label` / `Led` с `(bank, idx)`, цикл UI как в `example_mech/app_main.cpp` (lock → `take` → `apply`).
4. `platformio.ini`: env с `board_build.cmake_extra_args = -DPANEL_EXAMPLE=example_X`.
5. При host-тестах карты — добавить `X_regs.cpp` в `tests/CMakeLists.txt` (по образцу `test_regs` / `mech_regs`).

Include root CMake остаётся `main/common`; заголовки примера — `"mb/X_regs.h"` из `app_main.cpp`.

## Частные (не обобщённые) решения

- **example_test:** legacy-монолит `Registers` + `ButtonView` над своими массивами, сегменты **Reserved** и **legacy_tail** @224; `multi_numeric == false` (смешанный FC06 enabled+color → **0x02**).
- **example_mech:** `SystemInputRegs` (input 0..2) отдельным дескриптором от `ButtonBank` click (3..6) — один FC03/04 на 0..6 отвергается **0x02**; задокументировано в [register_map.md](register_map.md). У банков `multi_numeric == true`.
- UI-цикл и геометрия экрана **дублируются** в `app_main.cpp` каждого примера.
- `app_config.h` **дублируется** (slave id, baud, таймауты).
- `multi_numeric` задаётся **на область** holding (`HoldingRegion`).
- Одна палитра **8** цветов (`kColorCount`) для всех компонентов; один шрифт **`lv_font_panel_ui_20`**.

## Удалённый legacy-код

Собственный Modbus-движок, `ButtonModel`, старые пути `main/mb/registers.h` как единственная карта, `modbus_device`, `lvgl_button_view`, `ui_sync_*` — заменены схемой `common` + примеры; детали PDU для учебной панели сохранены в `example_test/mb/test_regs.*`.

## См. также

- [register_map.md](register_map.md) — PDU и карты примеров
- [display.md](display.md) — RGB/LVGL
- [hw_test_plan.md](hw_test_plan.md) — проверка на железе с WB
- [../README.md](../README.md) — сборка