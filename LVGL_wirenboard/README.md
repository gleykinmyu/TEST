# LVGL Wiren Board teaching panel

Минимальная прошивка ESP-IDF для **Waveshare ESP32-S3-Touch-LCD-7** и **Modbus RTU** (Wiren Board RS-485). Переносимая логика — в `shared/`; unit-тесты на ПК без ESP-IDF.

## Версии (фиксированные)

| Компонент | Версия |
|-----------|---------|
| ESP-IDF | `>=5.5,<5.6` (PlatformIO `framework-espidf` ~3.50500.x) |
| LVGL | `^9.2` |
| esp_lvgl_adapter | `^0.5.2` |
| esp-modbus | `==2.1.4` (`main/idf_component.yml`) |
| Waveshare LCD port | `components/waveshare_rgb_lcd_port/` |

## Железо и RS-485

| Параметр | Значение |
|----------|----------|
| Плата | Waveshare ESP32-S3-Touch-LCD-7 (800×480 touch) |
| UART RS-485 | **UART1**, TX **GPIO 16**, RX **GPIO 15** (`main/app_config.h`) |
| Линия | **115200**, **8N2**, slave ID **17** |
| Modbus | esp-modbus — единственный владелец UART1 (`main/modbus_device.cpp`) |

Скорость: `build_flags = -DAPP_RS485_BAUD=<9600\|38400\|115200>`; согласовать с портом WB и `guard_interval_us` ([docs/architecture.md](docs/architecture.md)).

## Карта регистров

Подробно: **[docs/register_map.md](docs/register_map.md)**.

Кратко: holding **0..5** enabled, **6..11** color, метки **32+32×i** (FC16); input **0** map version, **1–2** BootId, **3..8** счётчики; discrete **0..5** = enabled ∧ удержание.

## Сборка и прошивка

Env: **`esp32s3_lcd7_cache64`** (`default_envs` в `platformio.ini`).

```bash
python -m platformio run -e esp32s3_lcd7_cache64
python -m platformio run -t upload -e esp32s3_lcd7_cache64
pio device monitor
```

Корень проекта — каталог с `platformio.ini` и `main/`. Профиль дисплея: `sdkconfig.esp32s3_lcd7_cache64`.

## Host unit-тесты

CMake (`shared/CMakeLists.txt`), исполняемый файл **`panel_tests`**:

```bash
cmake -S shared -B shared/build -G Ninja -DCMAKE_CXX_COMPILER=g++
cmake --build shared/build
ctest --test-dir shared/build --output-on-failure
```

Однострочник (PowerShell, без CMake):

```powershell
g++ -std=c++17 -Wall -Wextra -Werror -DWB_MASTER_ACTIVITY_TEST -Ishared/include @((Get-ChildItem shared/src/*.cpp).FullName) @((Get-ChildItem shared/tests/*.cpp).FullName) -o shared/build-host/panel_tests.exe
```

## USB-логи

Из `sdkconfig.esp32s3_lcd7_cache64`: консоль **UART0** @ 115200; доп. **USB Serial/JTAG**. Уровень по умолчанию **INFO**.

| Когда | Tag | Сообщение |
|-------|-----|-----------|
| Старт | `app` | `LVGL Wiren Board teaching panel` |
| Дисплей | `board` | `Waveshare RGB LCD + esp_lv_adapter ready PCLK=… Hz bounce_px=…` |
| Modbus | `esp_mb_slave` | `esp-modbus slave uid=17 UART1 115200 8N2 TX=16 RX=15` |
| Каждые 5 s | `esp_mb_slave` | `heap int free=… min=… spiram free=… min=… rsp=… exc=…` |

Верхняя строка UI: «Ожидание WB» → зелёная «Обмен с WB» после кадра к id 17 → красная «Нет опроса WB» после **3 s** без опроса (`kWbCommTimeoutMs`).

## Wiren Board

1. Шаблон: `wirenboard/templates/config-LVGLPanelTeaching.json` (`LVGLPanelTeaching`, `guard_interval_us`: **350** @ 115200).
2. Порт в `wb-mqtt-serial.conf` — пример в репозитории; `slave_id`: **17**.
3. Пример правила: `wirenboard/rules/panel-example.js`.

Аппаратные сценарии: **[docs/hw_test_plan.md](docs/hw_test_plan.md)**.

## Документация

| Файл | Тема |
|------|------|
| [docs/architecture.md](docs/architecture.md) | Компоненты, поток данных, новый виджет |
| [docs/register_map.md](docs/register_map.md) | Modbus PDU |
| [docs/display.md](docs/display.md) | RGB / LVGL |
| [docs/hw_test_plan.md](docs/hw_test_plan.md) | Чеклист с WB |

## UI

800×480, сетка 3×2, метки по умолчанию «Кнопка 1»..«6», палитра 8 цветов, отключённые кнопки — opacity 40%. Запись holding (FC06/FC16) → dirty-биты и `xTaskNotify` → `Button::apply(dirty)` без кэша (см. [docs/architecture.md](docs/architecture.md)).

## Структура репозитория

- `main/` — `app_main`, `modbus_device`, `board_driver`, `widgets/`
- `shared/` — `registers`, `modbus_rules`, UTF-8, тесты
- `components/` — LCD port, шрифт, `panel_shared`
- `wirenboard/` — шаблон устройства и пример правила