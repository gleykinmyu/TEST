# Карта регистров Modbus (PDU, 0-based)

Общий слой: `main/common/mb/{field.h,bank.h,mb_areas.*,modbus.hpp,.cpp}`, блокировка `reg_lock.h` (`RegGuard` → `Modbus::instance().lock()` / `unlock()`). Текст: `utf8_label.*`, `kTextRegs` = **32** (`ui/props.h`), палитра **8** цветов (`ui/palette.h`, `kColorCount`).

Модели примеров: `main/example_test/mb/test_model.{h,cpp}`, `main/example_mech/mb/mech_model.{h,cpp}`; общий блок идентификации — `main/common/mb/device_info.h` (`DeviceInfoBank`).

Функции: **FC02**, **FC03**, **FC04**, **FC06**, **FC16** (0x10). **FC23** отключён → **0x01**. Slave ID: **17** (`example_*/app_config.h`).

## Правила стека и `AreaTable`

Регистрация: `Bank::register_mb(registrar, h, i, d)` добавляет до трёх областей через `Modbus::add_areas` (или тестовый `TestRegistrar` в host-тестах). `AreaTable` (общий лимит **16** областей) отклоняет пересечения и **соприкосновения** диапазонов **одного типа** (см. [architecture.md](architecture.md): wb-mqtt-serial при `max_reg_hole=0` склеивает соседние PDU, esp-modbus не объединяет дескрипторы). Между банками одного типа в карте нужен **промежуток** адресов.

| Тип | Span | Дескриптор esp-modbus |
|-----|------|------------------------|
| Holding / Input | `count` регистров | `size = count × 2` байт |
| Discrete | `count` логических бит | `size = ⌈count/8⌉` байт |

- **Broadcast (UID 0):** обёртки → `MB_EX_NONE` без записи и без `wb_master_activity`.
- **FC02:** `check_discrete_read` — запрос целиком в одной discrete-области; `qty == 0` или `qty > 125` → **0x03**; иначе вне области → **0x02**.
- **FC16:** `check_fc16_frame` — длина PDU = `6 + byte_count`, `byte_count == qty×2`, `1 ≤ qty ≤ 123`; иначе **0x03**.
- **FC06 / FC16:** запись без дополнительной политики; после успеха стека — `route_holding_write` → dirty по per-item holding + `Modbus::notify_ui()`.
- **FC03/04:** обёртка не подменяет коды; **`quantity == 0` → 0x03** (ESP-Modbus). Запрос через границу **одного** дескриптора → **0x02**.

### Семантика полей UI (оба примера)

| Поле | Запись | Отображение |
|------|--------|-------------|
| `Enabled` / `State` | **0** — выкл., **≠0** — вкл.; значение в памяти **как записано** | вкл. при `!= 0` |
| `Color` | любое `uint16_t` | индекс вне **0..7** → `palette[0]` |
| `Text` | младший байт регистра = UTF-8; **FC06** и **FC16** (в т.ч. частичный блок) | невалидный UTF-8 → **`?`** (`label_regs_to_display`) |

Для подписей с ПЛК: писать **полным** блоком **32** регистра с нулевым заполнением хвоста.

---

## example_test (учебная панель)

Источник: `TestModel` — `DeviceInfoBank` (input **0..2**) и `ButtonBank<6>`. **`map_version` = 2** (`test_model.h`). Дескрипторы: input ×2 (разрыв **3..99**), holding ×1 (**0..203**), discrete ×1 (**0..5**), input click **100..105**.

### Holding (FC03 / FC06 / FC16), PDU **0..203**

| PDU | Содержимое |
|-----|------------|
| **0..5** | `Enabled` ×6 |
| **6..11** | `Color` ×6 |
| **12 + 32×i .. +31** | метка кнопки *i* (`i` = 0..5), **32** регистра |

Память holding: **204×2** байт.

### Input (FC04)

| PDU | Семантика |
|-----|-----------|
| **0** | `map_version` = **2** |
| **1..2** | `boot_id` hi/lo (u32 BE) |
| **100..105** | `click_count` кнопок 0..5 |

Чтение **0..105** одним FC04 → **0x02** (два дескриптора). Читать **0..2** и **100..105** отдельно.

### Discrete (FC02), PDU **0..5**

**1** если кнопка **enabled** (`!= 0`) и **удерживается** (`Pressed`).

---

## example_mech (испытательная карта)

Источник: `MechModel`. **`map_version` = 2**. Дескрипторы: **6** (device info input, кнопки H+I+D, labels holding, LEDs holding). Разрывы PDU **136..999**, **1066..1999** память не занимают.

### Holding

| Блок | PDU | Содержимое |
|------|-----|------------|
| Кнопки ×4 | **0..135** | enabled **0..3**, color **4..7**, text **8..135** (4×32) |
| Подписи ×2 | **1000..1065** | color **1000..1001**, text **1002..1065** |
| LED ×4 | **2000..2007** | color **2000..2003**, state **2004..2007** |

### Input

| Область | PDU | Семантика |
|---------|-----|-----------|
| `DeviceInfoBank` | **0..2** | **0** `map_version` = **2**; **1–2** `boot_id` |
| `ButtonBank` click | **100..103** | счётчики нажатий кнопок 0..3 |

Чтение **0..103** одним FC04 → **0x02**. Читать **0..2** и **100..103** отдельно.

### Discrete

PDU **0..3** — `pressed` (enabled ∧ удержание).

### Индексы UI ↔ регистры

| | Кнопки (idx) | Label (idx) | LED (idx) |
|---|--------------|-------------|-----------|
| Механизм 1 | 0 ВВЕРХ, 1 ВНИЗ | 0 | 0 верх., 1 ниж. |
| Механизм 2 | 2, 3 | 1 | 2, 3 |

Логика механизмов — в **ПЛК**; `Enabled` на панели не блокирует ПЛК.

---

## Коды исключений (сводка)

| Код | Когда |
|-----|--------|
| 0x01 | Неподдерживаемая функция (в т.ч. FC23) |
| 0x02 | Вне дескриптора / FC02 вне discrete; чтение input/holding через разрыв между банками |
| 0x03 | FC16 неверная длина PDU / qty; FC02 `qty` 0 или >125; FC03/04 `qty` 0; FC03/04 `qty` ≥126 (стек) |

## Шаблоны Wiren Board

| Пример | Файл шаблона | `device_type` |
|--------|----------------|---------------|
| example_test | `wirenboard/templates/config-LVGLPanelTeaching-r2.json` | `LVGLPanelTeaching-r2` |
| example_mech | `wirenboard/templates/config-LVGLPanelMech-r1.json` | `LVGLPanelMech-r1` |

Правило суффикса **-rN** при правках шаблона — [AGENTS.md](../AGENTS.md).