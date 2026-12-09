# Карта регистров Modbus (PDU, 0-based)

Общий слой: `main/common/mb/{field.h,bank.h,mb_areas.*,register_access.*,modbus.hpp,.cpp}`, блокировка `reg_lock.h` / `reg_lock.cpp` (`RegGuard` → общая mutex). Текст: `utf8_label.*`, `kTextRegs` = **32** (`ui/props.h`), палитра **8** цветов (`ui/palette.h`, `kColorCount`).

Модели примеров: `main/example_test/mb/test_model.{h,cpp}`, `main/example_mech/mb/mech_model.{h,cpp}`; общий блок идентификации — `main/common/mb/device_info.h` (`DeviceInfoBank`).

Функции: **FC02** (discrete), **FC03**, **FC04**, **FC06**, **FC16** (0x10). **FC01 / FC05 / FC15** — только если в карте зарегистрирована область **Coils** (в примерах ниже **нет** → стек/callback даёт **0x02**). **FC23** отключён → **0x01**. Slave ID: **17** (`example_*/app_config.h`).

## Правила стека и `AreaTable`

Регистрация: `Bank::register_mb(registrar, …)` добавляет до четырёх `AreaSpec` через `Modbus::add_areas` → `RegisterAccess` (или `TestRegistrar` в host-тестах). `AreaTable` (лимит **16** областей) хранит `AreaSpec`, поиск — `find(type, addr, count)`; отклоняет пересечения и **соприкосновения** диапазонов **одного типа** (см. [architecture.md](architecture.md): wb-mqtt-serial при `max_reg_hole=0` склеивает соседние PDU, запрос должен целиком попадать в одну область). Между банками одного типа в карте нужен **промежуток** адресов. Карта **замораживается** при `modbus.start()`.

| Тип | `AreaSpec::count` | Память |
|-----|-------------------|--------|
| Holding / Input | регистры | `uint16_t[count]` |
| Discrete / Coils | **логические биты** | `⌈count/8⌉` байт, LSB-first при упаковке в PDU |

- **Broadcast (UID 0):** в ESP-callbacks не доходит до `RegisterAccess` — без записи, без ответа, без `wb_master_activity` и без `reg_ok`/`reg_err`.
- **FC03/04/06/16 (holding), FC04 (input):** `RegisterAccess` — запрос целиком в одной области; иначе **0x02**; `count == 0` в access → **0x02** (маппинг `IllegalAddress`). Дополнительно стек может вернуть **0x03** (напр. `qty == 0` до callback, `qty ≥ 126` за один FC03/04).
- **FC02 (discrete):** как выше по области; лимит **`quantity` 1..1999** — штатный ESP-Modbus, не прошивка.
- **FC16:** обёртка `esp_check_fc16_pdu` — длина PDU = `6 + byte_count`, `byte_count == qty×2`, `1 ≤ qty ≤ 123`; иначе **0x03** (до `RegisterAccess`).
- **FC15:** обёртка `esp_check_fc15_pdu` — согласованность `qty`, `byte_count`, длины PDU; иначе **0x03**.
- **FC06 / FC16:** после успешной записи holding — `WriteSink` → dirty по затронутым полям + один `notify_ui()` из write-hook.
- Запись из UI под `RegGuard`; локально: `set_and_mark` + `notify_ui()` (см. [architecture.md](architecture.md)).

### Семантика полей UI (оба примера)

| Поле | Запись | Отображение |
|------|--------|-------------|
| `Enabled` / `State` | **0** — выкл., **≠0** — вкл.; значение в памяти **как записано** | вкл. при `!= 0` |
| `Color` | любое `uint16_t` | индекс вне **0..7** → `palette[0]` |
| `Text` | младший байт регистра = UTF-8; **FC06** и **FC16** (в т.ч. частичный блок) | невалидный UTF-8 → **`?`** (`label_regs_to_display`) |

Для подписей с ПЛК: писать **полным** блоком **32** регистра с нулевым заполнением хвоста.

---

## example_test (учебная панель)

Источник: `TestModel` — `DeviceInfoBank` (input **0..2**) и `ButtonBank<6>`. **`map_version` = 2** (`test_model.h`). Области: input ×2 (разрыв **3..99**), holding ×1 (**0..203**), discrete ×1 (**0..5**), input click **100..105**. Coils **нет**.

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

Чтение **0..105** одним FC04 → **0x02** (две области). Читать **0..2** и **100..105** отдельно.

### Discrete (FC02), PDU **0..5**

**1** если кнопка **enabled** (`!= 0`) и **удерживается** (`Pressed`).

---

## example_mech (испытательная карта)

Источник: `MechModel`. **`map_version` = 2**. Области: device info input, кнопки H+I+D, labels holding, LEDs holding. Разрывы PDU **136..999**, **1066..1999** память не занимают. Coils **нет**.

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
| 0x01 | Неподдерживаемая функция (в т.ч. **FC23**) |
| 0x02 | `RegisterAccess`: вне области, `count==0` в access, чтение через разрыв между банками; discrete/coils не в одной области; **FC01/05/15** без области Coils |
| 0x03 | FC15/FC16 неверная длина PDU / `qty` / `byte_count`; штатные проверки ESP-Modbus (**FC03/04** `qty` 0, **FC03/04** `qty` ≥126 за запрос, и т.п.) |
| 0x04 | `DeviceFailure` / `MB_EINVAL` / `MB_EIO` из callback (напр. `nullptr` буфера) |

Маппинг `RegisterAccess::Result` в ESP-адаптере — [architecture.md](architecture.md).

## Шаблоны Wiren Board

| Пример | Файл шаблона | `device_type` |
|--------|----------------|---------------|
| example_test | `wirenboard/templates/config-LVGLPanelTeaching-r2.json` | `LVGLPanelTeaching-r2` |
| example_mech | `wirenboard/templates/config-LVGLPanelMech-r1.json` | `LVGLPanelMech-r1` |

Правило суффикса **-rN** при правках шаблона — [AGENTS.md](../AGENTS.md).