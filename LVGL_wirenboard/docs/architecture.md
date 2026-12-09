# Архитектура прошивки

Сборка: **PlatformIO** (`esp32s3_lcd7_cache64` → `example_test`, `esp32s3_lcd7_mech` → `example_mech`), плата **Waveshare ESP32-S3-Touch-LCD-7**, Modbus RTU — **esp-modbus 2.1.4** (`main/idf_component.yml`).

## Компоненты

| Слой | Каталог / модуль | Назначение |
|------|------------------|------------|
| UI | `main/common/ui/{props.h,palette.h,ui_config.h,ui_task.*}`, `button/`, `label/`, `led/`, `lvgl_comm_indicator.*` | Шаблонные виджеты `ui::Button<B>` / `Label<B>` / `Led<B>` |
| Экраны примеров | `main/example_test/ui/test_screen.*`, `main/example_mech/ui/{mech_screen.*,mech_card.*}` | `build` / `update` / `dirty`; передаются в `ui_task_start` |
| LVGL 9 | managed `espressif/esp_lvgl_adapter` | RGB, тач, `esp_lv_adapter_lock` |
| Панель | `components/waveshare_rgb_lcd_port/` | RGB LCD + GT911 |
| Шрифт | `components/panel_font/` | `lv_font_panel_ui_20` |
| Банки | `main/common/mb/{field.h,bank.h,dirty.h}` | `Bank<N, Holding<…>, Input<…>, Discrete<…>>`, SoA, auto-offset, `DirtyMask<N>` |
| Device info | `main/common/mb/device_info.h` | `DeviceInfoBank` — `map_version`, `boot_id` hi/lo |
| Области Modbus | `main/common/mb/mb_areas.*` | `AreaTable`, `check_fc16_frame` |
| Modbus slave | `main/common/mb/modbus.hpp`, `modbus.cpp` | Класс `panel::Modbus`: ctor → `add_areas` → `start`; обёртки FC02/03/04/06/10 |
| Текст | `main/common/mb/utf8_label.*` | упаковка/показ меток (1 байт/регистр) |
| Синхронизация | `main/common/mb/reg_lock.h` | `RegGuard` → `Modbus::instance().lock()` / `unlock()` |
| Дисплей / UART | `main/common/board_driver.*` | `display_init`, GPIO RS-485 |
| Модель примера | `main/example_*/mb/*_model.{h,cpp}` | `TestModel` / `MechModel`: банки, `init`, `register_mb` |
| `app_main` | `main/example_*/app_main.cpp` | `static` модель + `static Modbus`, экран, `ui_task_start` |

Зависимости: **`common/ui` → `common/mb`** (без прямого esp-modbus в UI, кроме `notify_ui` / `set_ui_task`).

## Модель банка регистров

Типы полей (`field.h`):

- `RegisterField<W>` — **W** регистров **на элемент** (`kPerItem = true`).
- `BlockField<K>` — **K** регистров **на банк**.
- `BitField` — один бит **на элемент** в discrete-паке.

Алиасы UI (`button_bank.h`, `label_bank.h`, `led_bank.h`):

| Банк | Holding | Input | Discrete |
|------|---------|-------|----------|
| `ButtonBank<N>` | `Enabled`, `Color`, `Text` | `ClickCounter` | `Pressed` |
| `LabelBank<N>` | `Color`, `Text` | — | — |
| `LedBank<N>` | `Color`, `State` | — | — |

**Доступ:** `bank.get<F>(i)` / `set<F>(i, v)` только под **`RegGuard`**. Для `Text` — `std::array<uint16_t, 32>`.

**Dirty:** запись holding из Modbus → `holding_sink` → `mark_range`; UI: `dirty().take(fn)` → `update()`.

**Регистрация:** шаблон `Bank::register_mb(Registrar& r, holding_start[, input_start[, discrete_start]])` — всё-или-ничего. `Registrar` — `panel::Modbus` или `TestRegistrar` в host-тестах (`tests/mb_registrar.h`). Статическое время жизни банков обязательно.

### Промежуток между областями одного типа

`AreaTable::validate` отклоняет диапазоны одного типа, которые **пересекаются или соприкасаются**. Причина: **wb-mqtt-serial** при `max_reg_hole=0` объединяет соседние адреса в один запрос, а **esp-modbus** не склеивает несколько дескрипторов в одном ответе. В карте между банками одного типа (например `DeviceInfoBank` input **0..2** и счётчики **100..**) оставляют **дырку** в PDU; host-тест `tests/test_mb_areas.cpp` (`test_adjacent_same_type_rejected`).

## Modbus: жизненный цикл

1. **`static panel::Modbus modbus(cfg)`** в `app_main` — единственный экземпляр (`Modbus::instance()`).
2. **`model.register_mb(modbus)`** — цепочка `DeviceInfoBank` + виджетные банки через `register_mb`.
3. **`modbus.start()`** — отказ, если не было успешной регистрации областей. Иначе: подмена handlers FC02/03/04/06/10, удаление FC23, `mbc_slave_start`, задача `mb_events`, диагностический таймер.
4. **`modbus.set_ui_task`** (из `ui_task_start`) / **`notify_ui`** после успешной FC06/FC16.

Обёртка: prologue (игнор uid **0**); FC02 — `check_discrete_read`; FC10 — `check_fc16_frame`; стандартный handler; на успешной записи holding — `route_holding_write`, `notify_ui`.

PDU и адреса — [register_map.md](register_map.md).

## Поток данных

```mermaid
flowchart TB
  subgraph host [Wiren Board]
    WB[wb-mqtt-serial master]
  end
  subgraph esp [ESP32-S3]
    MB[esp-modbus slave]
    W[panel_wrap_fc*]
    AT[AreaTable + banks]
    E[mb_event_task]
    UI[ui_task / Screen]
    ADP[esp_lvgl_adapter core 1]
    C[CommIndicator]
    T[GT911 touch]
  end
  WB -->|UART1 115200 8N2 id 17| MB
  MB --> W --> AT
  W -->|uid=17| A[wb_master_activity_note]
  MB -->|register events| E
  W -->|dirty + notify_ui| UI
  E -->|drain queue only| E
  T --> ADP
  UI -->|display lock then update| Widgets
  UI --> C
  ADP --> LCD[RGB 800x480]
```

1. **Master → банки:** esp-modbus пишет в буферы дескрипторов; обёртки проверяют FC02/FC16.
2. **Запись holding → UI:** dirty + `notify_ui`; **LVGL не под `RegGuard`.**
3. **UI:** объект экрана (`TestScreen` / `MechScreen`): `build` / `update` / `dirty`; `ui_task_start(screen, modbus)`.
4. **Тач:** под `RegGuard` — `Pressed`, `ClickCounter`; disabled не держит `Pressed` и не считает клики.

Задача **`mb_events`** — только слив очереди `mbc_slave_get_param_info` (см. комментарии в `modbus.cpp`).

## Задачи и ядра

| Задача | Core | Примечание |
|--------|------|------------|
| `lvgl_ui_task` | 1 | priority **4** |
| esp_lvgl_adapter | 1 | `task_core_id = 1` |
| `mb_events` | 0 | priority **5** |

RS-485: baud `APP_RS485_BAUD`, 8N2, id **17**, TX **16**, RX **15**, UART **1**. `guard_interval_us` **350** @ 115200 в шаблоне WB.

## Как добавить новый компонент

Слой **`modbus.cpp`** / **`mb_areas.*`** для нового виджета **не меняется** — новые поля и банк; образец — host-тест `tests/test_bank_new.cpp` (`SliderBank`).

1. **Свойства** — в `props.h` или рядом с банком.
2. **Банк** — alias на `Bank<…>`.
3. **Модель** — структура с банками, `init()`, `register_mb(Modbus&)` (или `Registrar&` для тестов). Учесть **промежуток** PDU между банками одного типа.
4. **Виджет** — `ui::…<B>` по образцу `button/button.h`.
5. **Экран** — класс с `build` / `update` / `dirty`; `app_main`: `static` модель + `Modbus`, `ui_task_start(screen, modbus)`.
6. **Wiren Board:** карта в [register_map.md](register_map.md), `map_version++` в прошивке, новый шаблон `config-<Name>-rN.json` (правило **-rN** — [AGENTS.md](../AGENTS.md)).
7. Host: подключить `*_model.cpp` в `tests/CMakeLists.txt` при новой карте.

Палитра: `palette_color(index)` — индекс **≥ 8** → `palette[0]`.

## Как создать новый пример

1. Каталог `main/example_X/`: `app_main.cpp`, `app_config.h`, `mb/X_model.{h,cpp}`, `ui/X_screen.*`.
2. `platformio.ini`: env с `-DPANEL_EXAMPLE=example_X`.
3. Не собирать два env параллельно — общий `managed_components`.

## Частные решения примеров

- **example_test:** `TestModel` — `DeviceInfoBank` @ input **0**, `ButtonBank<6>`; holding **0..203**, click **100..105**; экран `ui::TestScreen`. Поведение записи — стандартное ESP-Modbus + семантика UI (см. register_map).
- **example_mech:** `MechModel` — те же device info, `ButtonBank<4>`, `LabelBank<2>` @ **1000**, `LedBank<4>` @ **2000**; `MechScreen` + `MechCard`.

## См. также

- [register_map.md](register_map.md) — PDU и карты
- [display.md](display.md) — RGB/LVGL
- [hw_test_plan.md](hw_test_plan.md) — проверка на железе
- [../README.md](../README.md) — сборка и host-тесты