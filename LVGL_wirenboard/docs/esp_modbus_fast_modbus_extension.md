# Расширение ESP-Modbus 2.1.4 под Fast Modbus Wiren Board

**Контекст:** вариант **F** (`latency_f_espmodbus`, `main/modbus_esp_slave.cpp`) — неизменяемый эталон стабильных штатных FC на стенде. Исследование по клону **v2.1.4** (тег `bdf12b5`, путь `.research/esp-modbus-v2.1.4`). Прошивка в этой задаче **не менялась**.

**Версия в проекте:** `components/latency_f_espmodbus/idf_component.yml` → `espressif/esp-modbus ==2.1.4`, IDF 5.5.x.

**Лицензия:** `LICENSE` — **Apache-2.0** (форк и минимальные патчи совместимы с проприетарным кодом приложения при сохранении NOTICE).

**Жёсткое ограничение:** один владелец UART RS-485. Нельзя одновременно `mbc_slave_*` (esp-modbus) и `modbus_uart_task` / `board::uart_*` на том же `UART_NUM`.

---

## 1. Полный тракт UART RX → TX (slave RTU)

| Шаг | Файл | Функция | Строки (≈) | Суть |
|-----|------|---------|------------|------|
| Установка драйвера | `modbus/mb_ports/serial/port_serial.c` | `mb_port_ser_create` | 246–254 | `uart_driver_install`, `uart_set_rx_timeout(port, 3)` (символы), `uart_set_always_rx_timeout(true)` |
| RX-события | `port_serial.c` | `mb_port_ser_task` | 143–177 | `UART_DATA` + `timeout_flag` → длина из FIFO, отбрасывает `size <= MB_SER_PDU_SIZE_MIN` (3), иначе `EV_FRAME_RECEIVED` |
| Опрос FSM | `modbus/mb_controller/serial/mbc_serial_slave.c` | `mbc_ser_slave_task` | 26–41 | Цикл `mbs_poll()` |
| Приём кадра | `modbus/mb_objects/mb_slave.c` | `mbs_poll` → `EV_FRAME_RECEIVED` | 480–501 | `transp->frm_rcv()` |
| CRC + вырезание PDU | `modbus/mb_transports/rtu/rtu_slave.c` | `mbs_rtu_transp_receive` | 126–165 | `mb_port_ser_recv_data` → `mb_crc16==0` → `*recv_addr=buf[0]`, PDU с `MB_SER_PDU_PDU_OFF` |
| Фильтр адреса | `mb_slave.c` | `mbs_poll` | 487–494 | Только `mb_address`, `MB_ADDRESS_BROADCAST` (0), TCP-pseudo |
| FC / handler | `mb_slave.c` | `EV_EXECUTE` + `mbs_check_invoke_handler` | 504–508, 99–114 | Handler: `(inst, pdu_at_func, *len)` |
| Ответ | `mb_slave.c` | `EV_EXECUTE` | 509–529 | Исключение → exception PDU; `frm_send(rcv_addr, …)` если не broadcast 0 |
| Сборка ADU + CRC | `rtu_slave.c` | `mbs_rtu_transp_send` | 168–198 | Адрес = аргумент `slv_addr`; CRC; `mb_port_ser_send_data` |
| TX | `port_serial.c` | `mb_port_ser_send_data` | 324–347 | `uart_write_bytes`, `uart_wait_tx_done`, flush RX перед TX |

**T3.5:** для slave RTU таймер порта создаётся (`rtu_slave.c:63`, макрос `MB_RTU_GET_T35_VAL` в `rtu_transport.h:34–40`), но `mbs_rtu_transp_timer_expired` (`rtu_slave.c:213–221`) **не участвует в приёме** — конец кадра задаёт только **UART RX timeout (3 символа)**.

**Сопоставление с F:** `modbus_esp_slave.cpp:75–153` — handler пересобирает RTU и зовёт `ModbusRegisterServer::process`; адрес 0 → `MB_EX_NONE` без ответа (как broadcast Modbus).

---

## 2. Регистрация пользовательского обработчика 0x46

| Уровень | Файл | Функция | Строки | Поведение |
|---------|------|---------|--------|-----------|
| Public API | `modbus/mb_controller/common/esp_modbus_common.c` | `mbc_set_handler` | 16–30 | → `mbs_set_handler` для slave |
| Объект slave | `modbus/mb_objects/mb_slave.c` | `mbs_set_handler` | 48–55 | Таблица обработчиков |
| Валидация FC | `modbus/mb_objects/functions/mbfunc_handling.c` | `mb_set_handler` | 10–17 | `MB_FUNC_CODE_MIN..MB_FUNC_CODE_MAX` (`mb_func.h:16`, max **0x7F**) → **0x46 допустим** |

| Подход | Объём | Комментарий |
|--------|-------|-------------|
| **Public API** | 0 LOC в lib | `mbc_set_handler(ctx, 0x46, handler)` — достаточно для **unicast** на `uid` устройства, если кадр прошёл фильтр адреса |
| **Minimal patch** | не нужен для регистрации | — |
| **Fork** | не нужен для регистрации | — |

**Ограничение:** запросы **0xFD + 0x46** до handler **не доходят** (п. 3–4).

---

## 3. Фильтрация адреса ведомого

| Место | Файл | Строки | Логика |
|-------|------|--------|--------|
| Основной фильтр | `mb_slave.c` | 487–494 | `rcv_addr == mb_address \|\| rcv_addr == 0 \|\| TCP…` |
| Константы | `mb_proto.h` | 16–18 | `MB_ADDRESS_BROADCAST=0`, `MB_ADDRESS_MAX=247` |
| Создание slave | `mbc_serial_slave.c` | 234–236 | `pcomm_info->uid <= MB_ADDRESS_MAX` — **0xFD нельзя задать как uid** |
| Приём ADU | `rtu_slave.c` | 152 | Адрес сохраняется без отсечения «нестандартных» значений до `mbs_poll` |

| Подход | Объём изменений | Суть |
|--------|-----------------|------|
| **Public API** | **недостаточно** | Нет API «принять 0xFD» |
| **Minimal patch** | **~15–25 LOC** | В `mbs_poll` добавить, напр.: `rcv_addr == 0xFD` (или `panel::kFastModbusBroadcastAddr`) **и** FC 0x46 / общий WB-бродкаст |
| **Fork** | те же изменения + тесты | Имеет смысл закрепить в ветке `wirenboard-fast` |

Проект: `shared/include/modbus_map.h` — `kFastModbusBroadcastAddr = 0xFD`; стандартный парсер уже принимает 0xFD (`modbus_rtu`).

---

## 4. Приём расширенного broadcast 0xFD

См. п. 3: после CRC кадр с `buf[0]==0xFD` валиден в `mbs_rtu_transp_receive`, но **отбрасывается** в `mbs_poll:487–494`.

| Подход | Объём |
|--------|-------|
| Public API | Нет |
| Minimal patch / fork | **~15–25 LOC** в `mb_slave.c` (условие «наш» = uid **или** 0xFD для выбранных FC) |

**Не путать** с Modbus broadcast **0x00**: для 0x00 handler вызывается, ответ не отправляется (`mb_slave.c:510–534`). В F адрес 0 не обрабатывается в `panel_mbs_fc_handler` (`modbus_esp_slave.cpp:81–83`).

---

## 5. Ответ с адресом 17 (uid) или 0xFD

| Сценарий WB | Требование | Блокировка в 2.1.4 |
|-------------|------------|-------------------|
| Poll `FD 46 10 …` | События: **`11 46 11 …`** (uid в ADU) | `frm_send(..., mbs_obj->rcv_addr, …)` → подставит **0xFD** |
| Нет событий | **`FD 46 12 …`** (ACK на 0xFD) | `mbs_rtu_transp_send`: `slv_addr > MB_MASTER_TOTAL_SLAVE_NUM` (247) → **MB_EINVAL** для **253** (`rtu_slave.c:174–176`, `mb_config.h:173`) |
| Unicast 0x46 на uid | Ответ с uid | **Работает** без патча (17 ≤ 247) |

`FastModbusEngine` (`fast_modbus.cpp:205–235`): `build_events_response` → `server_id_`; `build_no_events_response` → **0xFD**.

| Подход | Объём | Изменения |
|--------|-------|-----------|
| Public API | Нет | Handler меняет только PDU; адрес TX задаёт `frm_send` |
| Minimal patch | **~40–80 LOC** | (a) Разрешить `slv_addr == 0xFD` в `mbs_rtu_transp_send`; (b) для FC 0x46 в `EV_EXECUTE` брать адрес ответа из **первого байта сформированного ADU** или поля контекста, а не `rcv_addr` |
| Fork | + unit-тесты на send | Рекомендуемый носитель WB-семантики |

---

## 6. Тайминги RTU для Fast Modbus

| Механизм | Где | Строки | Заметка |
|----------|-----|--------|---------|
| Конец кадра RX | `port_serial.c` | 18, 250–254 | `MB_SERIAL_TOUT = 3` символа (~0.26 ms/симв @115200 8N2 → ~0.78 ms тишины) |
| T3.5 (не для slave RX) | `rtu_transport.h` | 34–40 | @115200 → 35×50µs = 1.75 ms — **не используется** на приёме slave |
| `response_tout_ms` | `rtu_slave.c` create | — | **Не читается** (в отличие от `rtu_master.c:72–73`) |
| Semaphore TX/RX | `port_serial.c` | `mb_port_ser_send_data` / `recv_data` | 302, 330 |

| Подход | Объём | Действие |
|--------|-------|----------|
| Public API | **частично** | Бодрейт/8N2 через `mb_communication_info_t` — да; inter-frame — нет |
| Minimal patch | **~10–30 LOC** | Kconfig или `ser_opts.test_tout_us` / новое поле → `uart_set_rx_timeout` в `mb_port_ser_create`; опционально пост-обработка задержки перед TX в `mbs_poll` |
| Fork | предпочтительно для WB | Зафиксировать тайминги под стенд + регрессия против F |

Мастер WB (wb-mqtt-serial) учитывает **окна арбитража** (~9 окон для server_id 17, см. `docs/modbus_uart_event_g.md`); критична задержка **RX end → TX start**, а не только T3.5.

---

## 7. Арбитраж через низкоуровневый UART transport

В esp-modbus **нет** протокола арбитража (доминантный 0xFF / рецессивная тишина, окна <800 µs). Единственная точка TX slave — `mb_port_ser_send_data` (`port_serial.c:324–347`): цельный `uart_write_bytes`.

Текущая production-логика панели **тоже не генерирует** арбитражные 0xFF (`modbus_uart_task.cpp` — прямой `uart_write` ответа); успех на шине зависит от **времени ответа** в бюджете мастера.

| Подход | Объём | Риск |
|--------|-------|------|
| Public API | Нет | — |
| Minimal patch | **~150–350 LOC** | Хук до/после `uart_write_bytes`: задержка от метки RX (`recv_time_stamp` в `port_serial.c:307`), опциональная отправка 0xFF; нужна спецификация окон WB |
| Fork | то же + тесты на стенде | Высокий риск регрессии штатных FC (F) |

**Альтернатива без второго стека:** не дублировать `uart_driver_install`, а расширить **только** `mb_port_ser_send_data` в форке.

---

## 8. Интеграция `FastModbusEngine`

Движок: `shared/include/fast_modbus.h`, `shared/src/fast_modbus.cpp` — готовые **полные ADU** (`handle_frame`, `build_restart_event_frame`).

Сейчас интеграция в **G/C**: `modbus_uart_task.cpp:161–180`, `519` (restart), один UART.

| Подход | UART | Объём приложения | Объём lib |
|--------|------|------------------|-----------|
| **Public API only** | esp-modbus владеет UART | ~80–120 LOC adapter | **недостаточно** (0xFD, адрес ACK, unsolicited) |
| **Minimal patch + F-ветка** | один | adapter: вызов `handle_frame(frame_slave, …)` из handler 0x46; уведомления UI — как сейчас | п. 3–5, 9 |
| **Параллельный FastModbusEngine + esp-modbus** | **запрещено** | — | два `uart_driver_install` / гонки DE |

Рекомендуемый adapter (после патча send-адреса): handler 0x46 собирает RTU из `frame_ptr[-1]…`, зовёт движок; при успехе либо копирует PDU в буфер stack (если адрес ответа = uid), либо вызывает новый API **`mbc_slave_send_adu(void*, const uint8_t*, len)`** → `mb_port_ser_send_data` (патч **~30–50 LOC**).

Переиспользование **без** дублирования логики: `ModbusRegisterServer` остаётся для FC02/03/04/06/10 (как F); Fast — только 0x46.

---

## 9. Restart-сообщение (unsolicited)

Сейчас: `fast_modbus.cpp:36–39`, `modbus_uart_task.cpp:519–521` — `uart_write` при старте задачи.

В esp-modbus slave TX только из `mbs_poll` → `EV_EXECUTE` → `frm_send` (`mb_slave.c:522`). `EV_FRAME_TRANSMIT` на slave — пустой case (`537–538`). Unsolicited **нет** в public API.

| Подход | Объём |
|--------|-------|
| Public API | Нет |
| Minimal patch | **~40–70 LOC**: `mbc_slave_send_raw(ctx, adu, len)` + mutex с `mb_port_ser_bus_sema`; вызывать после `mbc_slave_start` |
| Fork | + документация API |

---

## 10. Лицензия

- Компонент: **Apache-2.0**, `LICENSE`, SPDX в исходниках.
- Зависимость в F: `espressif/esp-modbus ==2.1.4`.
- Fork: сохранить COPYRIGHT/NOTICE, указать изменения (NOTICE file).

---

## Сводная таблица (пункты 2–9)

| # | Возможность | Public API | Minimal patch | Fork |
|---|-------------|------------|---------------|------|
| 2 | FC 0x46 handler | Да | — | — |
| 3 | Фильтр uid / 0xFD | Нет | ~20 LOC `mb_slave.c` | да |
| 4 | Приём 0xFD | Нет | то же | да |
| 5 | Ответ 17 / 0xFD | Частично (только 17) | ~50–80 LOC `rtu_slave.c` + `mb_slave.c` | да |
| 6 | Fast тайминги | Частично (baud) | ~10–30 LOC `port_serial.c` | да |
| 7 | Арбитраж | Нет | ~150–350 LOC `port_serial.c` | да, высокий риск |
| 8 | FastModbusEngine | Нет | adapter + п.3–5,9 | да |
| 9 | Restart TX | Нет | ~40–70 LOC controller API | да |

**Оценка суммарно (без арбитража):** ~120–200 LOC в библиотеке + ~100 LOC приложения (новый env, не ломая F).

**С арбитражем:** +150–350 LOC, отдельная фаза стенда.

---

## Архитектурное решение для production (на базе F)

```mermaid
flowchart TB
  subgraph frozen [Эталон F - без изменений]
    F_env["env latency_f_espmodbus"]
    F_code["modbus_esp_slave.cpp"]
    F_lib["esp-modbus 2.1.4 upstream"]
    F_env --> F_code --> F_lib
  end

  subgraph prod [Целевая production-ветка]
    P_env["env esp32s3_*_prod_fast"]
    P_app["modbus_esp_slave_fast.cpp\nFC handlers + Fast adapter"]
    P_eng["FastModbusEngine + ModbusRegisterServer"]
    P_fork["esp-modbus-wb @2.1.4+patches"]
    P_env --> P_app --> P_eng
    P_app --> P_fork
  end

  UART[(UART RS-485 один владелец)]
  P_fork --> UART
```

1. **Заморозить F** как регрессионный эталон штатных FC (текущий `platformio.ini` env, без Fast).
2. **Завести форк** `esp-modbus-wb` от **2.1.4** (или `override_path` в component) с патчами п. 3–5 и 9; опционально п. 6–7 после замеров.
3. **Новый env** (не переписывая F): тот же каркас, что F (`mbc_slave_create_serial`, кастомные handlers), плюс `mbc_set_handler(0x46, …)` → `FastModbusEngine`; стартовый restart через `mbc_slave_send_raw`.
4. **Не подключать** `modbus_task::start` / `board::uart_rs485_init` в этом env.
5. **Дисплей / LVGL / cache** — без изменений (как в F).

### Риски

| Риск | Митигация |
|------|-----------|
| Расхождение с upstream esp-modbus | Ветка от 2.1.4, редкие cherry-pick, CI: F (upstream) + prod (fork) |
| 0xFD / ACK на шине | Патч send + стенд с полным `panel-template.json` |
| Latency / арбитраж | Сравнить RX→TX с F и с G; при неудаче — фаза 2 (п. 7) |
| Два стека на UART | Сборочные флаги взаимоисключающие (как сейчас F vs production) |
| G как альтернатива | G остаётся экспериментом event-UART; production целится в **F + fork**, не в G |

### Объём работ (оценка)

| Этап | Содержание | Человеко-дни |
|------|------------|--------------|
| A | Fork + патчи 3–5, 9, env, adapter, тесты `test_fast_modbus` + стенд 0x46 | 3–5 |
| B | Тайминги (6), замеры latency vs F | 1–2 |
| C | Арбитраж (7), если стенд требует | 3–7 |
| D | Документация, HANDOFF, регрессия F | 0.5–1 |

**Итог:** вариант **F** подтверждён как **скелет production** для штатного Modbus; **полный Fast Modbus** на том же UART достижим только через **минимальный fork транспорта/FSM** (не через один public API). Двойное владение UART недопустимо; **F** сохраняется неизменным эталоном.

---

## Ссылки в репозитории

- Эталон F: `main/modbus_esp_slave.cpp`, `components/latency_f_espmodbus/`
- Fast-движок: `shared/src/fast_modbus.cpp`
- Сравнение API: `docs/esp_modbus_feasibility.md`
- Event-UART G: `docs/modbus_uart_event_g.md`