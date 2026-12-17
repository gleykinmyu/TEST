# Архитектура прошивки

Сборка: **PlatformIO** (`esp32s3_lcd7_cache64` → `example_test`, `esp32s3_lcd7_mech` → `example_mech`), плата **Waveshare ESP32-S3-Touch-LCD-7**, Modbus RTU — **esp-modbus 2.1.4** (`main/idf_component.yml`). Доступ к памяти регистров — **библиотечно-независимый** `RegisterAccess`; сейчас к нему подключён адаптер ESP-Modbus (`esp_mb_callbacks.cpp`). Другая стека (напр. NanoModbus) — на этапе **компиляции**, контракт тот же.

## Компоненты

| Слой | Каталог / модуль | Назначение |
|------|------------------|------------|
| UI | `main/common/ui/{props.h,palette.h,ui_config.h,ui_task.*}`, `button/`, `label/`, `led/`, `lvgl_comm_indicator.*` | Шаблонные виджеты `ui::Button<B>` / `Label<B>` / `Led<B>` |
| Экраны примеров | `main/example_test/ui/test_screen.*`, `main/example_mech/ui/{mech_screen.*, motor_card.*, …}` | `build` / `update` / `dirty` / **`tick`**; `ui_task_start(UiApp, modbus)` |
| LVGL 9 | managed `espressif/esp_lvgl_adapter` | RGB, тач, `esp_lv_adapter_lock` |
| Панель | `components/waveshare_rgb_lcd_port/` | RGB LCD + GT911 |
| Шрифт | `components/panel_font/` | `lv_font_panel_ui_20` |
| Банки | `main/common/mb/{field.h,bank.h,dirty.h}` | `Bank<N, Holding<…>, Input<…>, Discrete<…>[, Coils<…>]>`, SoA, auto-offset, `DirtyMask<N>` |
| Device info | `main/common/mb/device_info.h` | `DeviceInfoBank` — `map_version`, `boot_id` hi/lo |
| Карта областей | `main/common/mb/{mb_areas.*,register_access.*}` | `AreaTable` / `AreaSpec`, `RegisterAccess` |
| Modbus slave | `main/common/mb/{modbus.hpp,modbus.cpp}` | Класс `panel::Modbus`: UART, `start`, `notify_ui`, диагностика |
| ESP-адаптер | `main/common/mb/{esp_mb_callbacks.cpp,esp_mb_glue.h,esp_pdu_check.h}` | Сильные `mbc_reg_*_slave_cb` → `RegisterAccess`; обёртки FC15/FC16 |
| Текст | `main/common/mb/utf8_label.*` | упаковка/показ меток (1 байт/регистр) |
| Синхронизация | `main/common/mb/{reg_lock.h,reg_lock.cpp}` | `RegGuard` → общая FreeRTOS-mutex (`reg_lock` / `reg_unlock`) |
| Дисплей / UART | `main/common/board_driver.*` | `display_init`, GPIO RS-485 |
| Модель примера | `main/example_*/mb/*_model.{h,cpp}` | `TestModel` / `MechModel`: банки, `init`, `register_mb` |
| `app_main` | `main/example_*/app_main.cpp` | `static` модель + `static Modbus`, экран, `ui_task_start` |

Зависимости: **`common/ui` → `common/mb`** (без прямого esp-modbus в UI, кроме `notify_ui` / `set_ui_task`).

## Модель банка регистров

Типы полей (`field.h`):

- `RegisterField<W>` — **W** регистров **на элемент** (`kPerItem = true`).
- `BlockField<K>` — **K** регистров **на банк**.
- `BitField` — один бит **на элемент** в discrete- или coils-паке.
- `Coils<…>` — пятый пак банка (опционально, по умолчанию пустой `Coils<>`).

Шаблон: **`Bank<N, Holding<HFs…>, Input<IFs…>, Discrete<DFs…>[, Coils<CFs…>]>`**. Битовые области в Modbus задаются **логическим** числом бит (`AreaSpec::count`); буфер discrete/coils — `⌈count/8⌉` байт, **без** защитных хвостовых байт.

Алиасы UI (`button_bank.h`, `label_bank.h`, `led_bank.h`):

| Банк | Holding | Input | Discrete |
|------|---------|-------|----------|
| `ButtonBank<N>` | `Enabled`, `Color`, `Text` | `ClickCounter` | `Pressed` |
| `LabelBank<N>` | `Color`, `Text` | — | — |
| `LedBank<N>` | `Color`, `State` | — | — |

В примерах **Coils нет** — управление битами только через **discrete** (FC02). Банк с выходными coils (иллюстрация):

```cpp
struct LampCoil : panel::BitField {};
using LampBank = panel::Bank<2,
    panel::Holding<>,
    panel::Input<>,
    panel::Discrete<>,
    panel::Coils<LampCoil>>;
// model.register_mb(modbus, kNoAddr, kNoAddr, kNoAddr, /* coils_start PDU */ 100);
```

**Доступ:** `bank.get<F>(i)` / `set<F>(i, v)` только под **`RegGuard`**. Для `Text` — `std::array<uint16_t, 32>`. Локальная запись с dirty из UI/логики:

```cpp
{ panel::RegGuard g; bank.set_and_mark<F>(i, v); }
modbus.notify_ui();
```

**Dirty:** запись holding/coils из Modbus → `WriteSink` в банке → `mark_range` / `mark_all`; per-item поле → один элемент, `BlockField` → весь банк. UI: `dirty().take(fn)` → `update()`.

**Регистрация:** `Bank::register_mb(registrar, holding_start[, input_start[, discrete_start[, coils_start]]])` — всё-или-ничего, до четырёх `AreaSpec`. `Registrar` — `panel::Modbus` или `TestRegistrar` в host-тестах (`tests/mb_registrar.h`). Статическое время жизни банков обязательно.

### Промежуток между областями одного типа

`AreaTable::validate` отклоняет диапазоны одного типа, которые **пересекаются или соприкасаются**. Причина: **wb-mqtt-serial** при `max_reg_hole=0` объединяет соседние адреса в один запрос, а **`RegisterAccess::find`** требует, чтобы весь запрос лежал в **одной** области. В карте между банками одного типа оставляют **дырку** в PDU; host-тест `tests/test_mb_areas.cpp` (`test_adjacent_same_type_rejected`).

## RegisterAccess

Контракт (`register_access.h` / `.cpp`):

- Адреса PDU **0-based**; holding/input — `count` в **регистрах**, discrete/coils — в **битах**.
- Буферы holding/input — нативный `uint16_t`; биты — **LSB-first** в ответе/запросе Modbus (бит 0 — первый запрошенный).
- Вне области, `count == 0`, переполнение адреса → `IllegalAddress`; `data == nullptr` → `DeviceFailure`.
- **Запись:** под `RegGuard` → память → `WriteSink` (ещё под lock) → **unlock** → `WriteHook` (у `Modbus` — один вызов `notify_ui()` на успешную транзакцию записи).
- Лимиты PDU/FC **не** проверяются здесь — ответственность адаптера стека.
- После `Modbus::start()` карта **замораживается** (`freeze()`); новые `add_areas` запрещены.

## Modbus: жизненный цикл

1. **`static panel::Modbus modbus(cfg)`** в `app_main` — единственный экземпляр (`Modbus::instance()`).
2. **`model.register_mb(modbus)`** — цепочка `DeviceInfoBank` + виджетные банки; только `add_areas` → `RegisterAccess`, **без** `mbc_slave_set_descriptor`.
3. **`modbus.start()`** — отказ, если не было успешной регистрации. Иначе: `access_.freeze()`, подмена handlers **только FC15/FC16** (проверка длины PDU), удаление **FC23**, `mbc_slave_start`, периодический лог heap + **`reg_ok` / `reg_err`**.
4. **`modbus.set_ui_task`** (из `ui_task_start`) / **`notify_ui`** после записи из Modbus (через hook) и после `set_and_mark` из UI.

PDU и адреса примеров — [register_map.md](register_map.md).

## Поток данных

```mermaid
flowchart TB
  subgraph host [Wiren Board]
    WB[wb-mqtt-serial master]
  end
  subgraph esp [ESP32-S3]
    MB[esp-modbus slave]
    CB[mbc_reg_*_slave_cb]
    RA[RegisterAccess + AreaTable]
    BK[banks]
    UI[ui_task / Screen]
    ADP[esp_lvgl_adapter core 1]
    C[Screen tick / CommIndicator]
    T[GT911 touch]
  end
  WB -->|UART1 115200 8N2 id 17| MB
  MB --> CB --> RA --> BK
  CB -->|uid=17| A[wb_master_activity_note]
  RA -->|WriteSink dirty + write hook| UI
  T --> ADP
  UI -->|display lock then update| Widgets
  UI --> C
  ADP --> LCD[RGB 800x480]
```

1. **Master → банки:** esp-modbus вызывает наши callbacks; broadcast (**UID 0**) отсекается **до** `RegisterAccess` (память не меняется, `reg_ok`/`reg_err` не растут).
2. **Запись holding/coils → UI:** dirty в `WriteSink`, затем один `notify_ui` из hook; **LVGL не под `RegGuard`.**
3. **UI:** объект экрана (`TestScreen` / `MechScreen`): `build` / `update` / `dirty` / **`tick`**; `ui_task` вызывает `tick` по таймеру (`kCommSyncMinUs`) для индикации связи и (в mech) `CommandAckTracker`, без глобального `CommIndicator` в `ui_task`.
4. **Тач:** под `RegGuard` — `Pressed`, `ClickCounter`; disabled не держит `Pressed` и не считает клики.

## Задачи и ядра

| Задача | Core | Примечание |
|--------|------|------------|
| `lvgl_ui_task` | 1 | priority **4** |
| esp_lvgl_adapter | 1 | `task_core_id = 1` |
| esp-modbus slave | 0 | внутренние задачи стека |

Отдельной задачи **`mb_events`** нет (очередь `mbc_slave_get_param_info` не используется).

RS-485: baud `APP_RS485_BAUD`, 8N2, id **17**, TX **16**, RX **15**, UART **1**. `guard_interval_us` **350** @ 115200 в шаблоне WB.

## Особенности ESP-Modbus 2.1.4

- Callbacks **`mbc_reg_holding/input/discrete/coils_slave_cb`** определены **сильно** в `esp_mb_callbacks.cpp` (отдельный TU **без** `esp_modbus_slave.h` / `mbcontroller.h`: иначе weak на декларациях перебили бы наши символы). Привязка: `esp_mb_bind(&access_)` в конструкторе `Modbus` (символ `esp_mb_bind` тянется в линк).
- **Нет** регистрации дескрипторов slave — вся карта только в `AreaTable`.
- Обёртки **FC15 / FC16** (`esp_pdu_check.h`) — согласованность `qty`, `byte_count` и длины PDU; при ошибке → исключение **0x03** и `reg_err++`. Остальные FC — штатные обработчики стека до callback.
- **FC23** снят с handler → **0x01**.
- **FC01 / FC05 / FC15** работают, если в карте есть область **Coils**; в учебных примерах её нет → **0x02** (нет coil memory в стеке).
- **FC02:** лимит количества бит — штатный стек (**1..1999**), не 125. Выход за одну discrete-область по-прежнему **0x02** через `RegisterAccess`.
- Исключения из callback: `IllegalAddress` → **0x02**; `MB_EINVAL` / `MB_EIO` (и прочие не-`ENOERR` кроме `ENOREG`) → **0x04**; `qty` 0 и прочие проверки стека — **0x03** где применимо.
- Диагностика раз в **5 s** (`tag esp_mb_slave`): **`reg_ok` / `reg_err`** — счётчики **регистровых операций** (вызовы callbacks с учётом `esp_mb_note_result`, без broadcast; плюс отказы проверки FC15/FC16). Не совпадают с числом RTU-ответов: запросы, отброшенные стеком до callback, и неизвестные FC не учитываются.
- Индикация связи (`wb_master_activity`) выставляется из callbacks при кадре на **slave_id** панели.

## Как добавить новый компонент

Слой **`register_access.*`** / **`mb_areas.*`** для нового виджета **не меняется** — новые поля и банк; образец — host-тест `tests/test_bank_new.cpp` (`SliderBank`).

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

- **example_test:** `TestModel` — `DeviceInfoBank` @ input **0**, `ButtonBank<6>`; holding **0..203**, click **100..105**; экран `ui::TestScreen`. Поведение записи — `RegisterAccess` + семантика UI (см. register_map).
- **example_mech:** `MechModel` — `DeviceInfoBank`, `ButtonBank<32>`, `LabelBank<1>` status, `LedBank<27>` (`map_version` **4**); UI `MechScreen` (`MechanicalControlScreen`): **3** вкладки (БЛОК 1 / БЛОК 2 / ШТАНКЕТЫ), **11** карточек мотора, **5** блоков питания, нижний `GlobalStatusBar`. Подробнее — [mech_ui.md](mech_ui.md).

## См. также

- [register_map.md](register_map.md) — PDU и карты
- [display.md](display.md) — RGB/LVGL
- [mech_ui.md](mech_ui.md) — UI example_mech
- [hw_test_plan.md](hw_test_plan.md) — проверка на железе
- [../README.md](../README.md) — сборка и host-тесты