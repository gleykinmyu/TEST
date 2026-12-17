# LVGL Wiren Board teaching panel

Прошивка ESP-IDF для **Waveshare ESP32-S3-Touch-LCD-7** и **Modbus RTU** (Wiren Board RS-485). Общий код — `main/common/` (класс `panel::Modbus`, банки регистров, UI, дисплей); исполняемый пример выбирается при сборке (`example_test` или `example_mech`). Host unit-тесты — `tests/` (без ESP-IDF).

## Версии (фиксированные)

| Компонент | Версия |
|-----------|--------|
| ESP-IDF | `>=5.5,<5.6` (PlatformIO `framework-espidf` ~3.50500.x) |
| LVGL | `^9.2` |
| esp_lvgl_adapter | `^0.5.2` |
| esp-modbus | `==2.1.4` (`main/idf_component.yml`) |
| Waveshare LCD port | `components/waveshare_rgb_lcd_port/` |

## Железо и RS-485

| Параметр | Значение |
|----------|----------|
| Плата | Waveshare ESP32-S3-Touch-LCD-7 (800×480 touch) |
| UART RS-485 | **UART1**, TX **GPIO 16**, RX **GPIO 15** (`board_driver.hpp`) |
| Линия | **115200**, **8N2**, slave ID **17** (`example_*/app_config.h`) |
| Modbus | esp-modbus — единственный владелец UART1 (`common/mb/modbus.cpp`) |

Скорость: `build_flags = -DAPP_RS485_BAUD=<9600\|38400\|115200>`; согласовать с портом WB и `guard_interval_us` ([docs/architecture.md](docs/architecture.md)).

## Примеры прошивки

| Env PlatformIO | Пример (`PANEL_EXAMPLE`) | Назначение |
|----------------|--------------------------|------------|
| **`esp32s3_lcd7_cache64`** (default) | `example_test` | Учебная панель 6 кнопок 3×2 |
| **`esp32s3_lcd7_mech`** | `example_mech` | **11** лебёдок/штанкетов: вкладки БЛОК 1 / БЛОК 2 / ШТАНКЕТЫ, питание **5** блоков, концевые LED (`map_version` **4**) |

Выбор: CMake `PANEL_EXAMPLE`; в `platformio.ini` — `board_build.cmake_extra_args = -DPANEL_EXAMPLE=…` (`main/CMakeLists.txt` собирает `common` + один каталог примера).

Карты регистров: **example_test** — `map_version` **2**, **example_mech** — **4** — [docs/register_map.md](docs/register_map.md). Память — **`RegisterAccess`**, на устройстве адаптер **esp-modbus**; UI и dirty — [architecture.md](docs/architecture.md), mech-экран — [docs/mech_ui.md](docs/mech_ui.md).

## Сборка и прошивка

Собирайте **по одному env за раз** (общий каталог `managed_components`):

```bash
python -m platformio run -e esp32s3_lcd7_cache64
python -m platformio run -e esp32s3_lcd7_mech
python -m platformio run -t upload -e esp32s3_lcd7_cache64
pio device monitor
```

Корень проекта — каталог с `platformio.ini` и `main/`. Профиль дисплея: `sdkconfig.esp32s3_lcd7_cache64`.

**Размеры (отчёт сборки):** `esp32s3_lcd7_cache64` — RAM **17988** Б, Flash **729865** Б; `esp32s3_lcd7_mech` — RAM **21680** Б, Flash **727909** Б.

## Host unit-тесты

CMake (`tests/CMakeLists.txt`), исполняемый файл **`panel_tests`**: библиотека `panel_core` (`mb_areas.cpp`, `utf8_label.cpp`, `test_model.cpp`, `mech_model.cpp`, stubs) + тесты `tests/test_*.cpp` (`test_bank_new`, `test_mb_areas`, `test_modbus_rules`, `test_mech_regs`, …).

```bash
cmake -S tests -B tests/build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```

На Windows при отсутствии CMake/Ninja в PATH:  
`C:\.platformio\packages\tool-cmake\bin`, `C:\.platformio\packages\tool-ninja`, при необходимости g++ из toolchain PlatformIO или MinGW.

## USB-логи

Из `sdkconfig.esp32s3_lcd7_cache64`: консоль **UART0** @ 115200; доп. **USB Serial/JTAG**. Уровень по умолчанию **INFO**.

| Когда | Tag | Сообщение |
|-------|-----|-----------|
| Старт | `app` / `app_mech` | стартовое сообщение примера |
| Дисплей | `board` | `Waveshare RGB LCD + esp_lv_adapter ready PCLK=… Hz bounce_px=…` |
| Modbus | `esp_mb_slave` | `esp-modbus slave uid=17 UART1 …` |
| Каждые 5 s | `esp_mb_slave` | `heap int free=… min=… spiram free=… min=… reg_ok=… reg_err=…` — счётчики регистровых callbacks (см. [architecture.md](docs/architecture.md)), не число RTU-ответов |

Нижняя строка связи (оба примера): «Ожидание WB» → «Обмен с WB» после кадра к id **17** → «Нет опроса WB» после **3 s** без опроса (`ui_config::kWbCommTimeoutMs`). В **example_mech** строка — часть `GlobalStatusBar` (дополнительно ошибки подтверждения команд).

## Wiren Board

| Пример | Шаблон |
|--------|--------|
| example_test | `wirenboard/templates/config-LVGLPanelTeaching-r2.json` (`LVGLPanelTeaching-r2`, `guard_interval_us`: **350** @ 115200) |
| example_mech | `wirenboard/templates/config-LVGLPanelMech-r3.json` (`LVGLPanelMech-r3`, карта v4) |
| example_mech (устар.) | `wirenboard/templates/config-LVGLPanelMech-r1.json` — учебная карта v2 |

Правка шаблона: суффикс **-rN** в имени файла, `device_type` и `title` — см. [AGENTS.md](AGENTS.md).  
Порт в `wb-mqtt-serial.conf` — пример в репозитории; `slave_id`: **17**. Пример правила: `wirenboard/rules/panel-example.js`. Правило example_mech: `wirenboard/rules/panel-mech.js`.

Аппаратные сценарии: **[docs/hw_test_plan.md](docs/hw_test_plan.md)**.

## Документация

| Файл | Тема |
|------|------|
| [docs/architecture.md](docs/architecture.md) | Банки, `Modbus`, UI, новый компонент |
| [docs/register_map.md](docs/register_map.md) | PDU и карты примеров |
| [docs/display.md](docs/display.md) | RGB / LVGL |
| [docs/hw_test_plan.md](docs/hw_test_plan.md) | Чеклист с WB |
| [docs/mech_ui.md](docs/mech_ui.md) | UI example_mech |

## UI

800×480, шрифт **`lv_font_panel_ui_20`**, палитра **8** цветов. **example_test:** сетка 3×2, метки «Кнопка 1»..«6», отключённые — opacity 40%. **example_mech:** вкладки, **11×** `MotorCard` **120×340**, `BlockPowerControl` по блокам; цвет кнопок с ПЛК, тайм-аут подтверждения команды **2000 ms** (`kCommandAckTimeoutMs`). Обновление: holding → dirty → `ui_task` / `update()` ([architecture.md](docs/architecture.md), [mech_ui.md](docs/mech_ui.md)).

## Структура репозитория

- `main/common/` — `board_driver`, `mb/` (`bank.h`, `field.h`, `dirty.h`, `device_info.h`, `mb_areas.*`, `register_access.*`, `esp_mb_callbacks.cpp`, `modbus.hpp`, `modbus.cpp`, `reg_lock.h`, `reg_lock.cpp`, `utf8_label.*`), `ui/` (`props.h`, `palette.h`, `ui_task.*`, `button/`, `label/`, `led/`, `lvgl_comm_indicator.*`)
- `main/example_test/` — `app_main.cpp`, `app_config.h`, `mb/test_model.*`, `ui/test_screen.*`
- `main/example_mech/` — `app_main.cpp`, `app_config.h`, `mb/mech_model.*`, `ui/mech_screen.*`, `motor_card.*`, `block_power_control.*`, `global_status_bar.*`, … (см. [mech_ui.md](docs/mech_ui.md))
- `main/CMakeLists.txt` — include root **`common`**
- `tests/` — host unit-тесты + `CMakeLists.txt`
- `components/` — LCD port, шрифт `panel_font`
- `wirenboard/` — шаблоны устройств и пример правила

Подключение из примера: `"mb/…"`, `"ui/…"`, `"board_driver.hpp"`. Общий код не включает заголовки примеров.