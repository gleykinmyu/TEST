# ESP-Modbus вместо собственного RTU-стека

Подробное исследование Fast Modbus (п. 1–10, fork/patch, тракт RX→TX): [esp_modbus_fast_modbus_extension.md](./esp_modbus_fast_modbus_extension.md).

## Вывод

Полная миграция на `espressif/esp-modbus` 2.1.4 нецелесообразна, пока нужен Fast Modbus. Публичного API недостаточно: нужен форк транспорта. Штатные FC имеет смысл сравнить на стенде env `latency_f_espmodbus`. Проводные цифры RX end→TX start в этой сессии не снимались.

## 1. Совместимость

- Проект: ESP-IDF 5.5.0 (`sdkconfig` строка версии, `main/idf_component.yml` `idf: >=5.5,<5.6`, PlatformIO `framework-espidf @ ~3.50500.0`).
- Библиотека: `espressif/esp-modbus` **2.1.4** (2026-10-01). Манифест: `idf: >=5.0`. В IDF 5.x нет встроенного freemodbus, `EXCLUDE_COMPONENTS freemodbus` не нужен. Версия зафиксирована `==2.1.4` в `components/latency_f_espmodbus/idf_component.yml`.
- Пример `examples/serial/mb_serial_slave`: `mbc_slave_create_serial`, дескрипторы областей, `mbc_set_handler` (в примере FC 0x41), затем `uart_set_pin` и `uart_set_mode(UART_MODE_RS485_HALF_DUPLEX)`. Half-duplex в примере требует RTS на DE. Наша плата — auto-DE, RTS нет, поэтому вариант F режим RS485 half-duplex не включает.

### Архитектура UART в 2.1.4 (исходники тега v2.1.4)

- `modbus/mb_ports/serial/port_serial.c`: своя задача `port_serial_task`, очередь UART длиной 20, `uart_driver_install`, `uart_set_rx_timeout(port, 3)` — конец кадра после 3 символов тишины (`UART_DATA` + `timeout_flag`). Очередь ждёт до 100 мс. Отдельного T3.5-таймера на приёме слейва нет: `mbs_rtu_transp_timer_expired` в `rtu_slave.c` пустой.
- CRC: `mbs_rtu_transp_receive` принимает кадр, если `mb_crc16(buf, length)==0`. Отправка дописывает CRC сама.
- Вторая задача `mbc_ser_slave` в `mbc_serial_slave.c` вызывает `mbs_poll`.
- Приоритет контроллера = `CONFIG_FMB_PORT_TASK_PRIO - 1` (Kconfig). В F: port prio 6, CPU0; контроллер prio 5, CPU0. LVGL остаётся на ядре 1, prio 4.
- Стеки: port 4096, controller 4096 (`sdkconfig.latency_f_espmodbus`).

### Сравнение с `main/modbus_uart_task.cpp`

- Свой стек: одна задача `modbus_uart`, core 0, prio 5, stack 8192. Приём — `uart_read` 128 байт с таймаутом 50 мс (A/C) или 5 мс (B/D). Кадр собирается по ожидаемой длине и CRC, без ожидания T3.5 после последнего байта. Короткий кадр не заполняет 128 байт, поэтому `uart_read_bytes` держит вызов до таймаута. Это главный вклад в задержку своего стека.
- ESP-Modbus отдаёт кадр сразу после ~3 символов тишины и не ждёт 5/50 мс. Перед TX в `mbs_poll` для RTU нет паузы (пауза есть только у ASCII, и она 0).

## 2. Fast Modbus — что умеет публичный API

Источники: `mb_slave.c` `mbs_poll`, `rtu_slave.c` `mbs_rtu_transp_send`, `mbfunc_handling.c`, `mb_proto.h`, спецификация Wiren Board `protocol.en.md`. Наш движок: `FastModbusEngine` в `shared/`.

| Требование | Публичный API 2.1.4 |
|---|---|
| Регистрация FC 0x46 | Да. `mbc_set_handler`, диапазон кодов 0x01..0x7F. Обработчик видит PDU с кода функции, не весь ADU. |
| Запрос на адрес 0xFD доходит до обработчика | Нет. `mbs_poll` принимает только `mb_address`, broadcast 0 и TCP-pseudo. 0xFD отбрасывается до обработчика. UID слейва не может быть 0xFD: проверка `uid <= 247`. |
| Broadcast 0x00 | Да в смысле Modbus: обработчик вызывается, ответ не шлётся. Это не адрес Fast Modbus. Текущий стек панели адрес 0 игнорирует и не пишет регистры; вариант F сохраняет это. |
| Ответ на 0xFD со своим адресом устройства | Нет. `frm_send` ставит адрес запроса (`rcv_addr`), обработчик его не меняет. События Fast Modbus (sub 0x11) должны уйти с адресом устройства, хотя запрос был на 0xFD. |
| Ответ с адресом 0xFD | Нет. `mbs_rtu_transp_send` возвращает `MB_EINVAL`, если `slv_addr > 247`. 0xFD = 253. Пустой ответ sub 0x12 как раз с адресом 0xFD (`FD 46 12 ...`). |
| Задержка ответа и арбитраж | Нет API. Арбитраж Fast Modbus — это не пауза перед ответом, а побитовые окна: доминантный бит = байт 0xFF, рецессивный = тишина, старт окна < 800 мкс после запроса. Слейвеский стек так не умеет. `vTaskDelay` внутри обработчика этого не заменяет. |
| Сообщение о перезагрузке | Нет публичной передачи без запроса. Слейв шлёт кадр только из `EV_EXECUTE`. Сейчас это `FastModbusEngine::build_restart_event_frame()` и `uart_write` в `modbus_task::start`. |
| `FastModbusEngine` без второго владельца UART | Не вставляется. Движок отдаёт готовый ADU со своим адресом. Стек отрежет адрес, подставит адрес запроса и сам владеет драйвером. Писать в тот же UART из движка — второй владелец. |

Итог раздела: чтобы сохранить Fast Modbus, нужно менять транспорт библиотеки (фильтр адреса, адрес ответа включая 253, незапрошенный TX под семафором порта, отдельный передатчик арбитражных окон). Это форк, а не настройка. Объём сопоставим с тем, что уже есть в `modbus_uart_task.cpp` + `fast_modbus.cpp`, плюс сопровождение форка при каждом обновлении Espressif.

## 3. Эксперимент F

- Env: `latency_f_espmodbus`. Флаги: `APP_RS485_BAUD=115200`, `APP_LATENCY_DIAG=1`, `APP_LVGL_NOTIFY_SYNC=1` (как вариант C), `APP_MODBUS_ESP_MODBUS=1`.
- Кэш F совпадает со sdkconfig вариантов A–D: instruction 32 КБ, data 64 КБ, линия data 64 Б (`sdkconfig.defaults`). Прошитый `sdkconfig.esp32s3_lcd7_cache64` другой (instruction 16 КБ, data 32 КБ, линия 64 Б) и в этой задаче не менялся. Сравнивать F нужно с C, не с production cache64: у C и F одна геометрия кэша.
- CMake-флаг передаётся через `board_build.cmake_extra_args`, потому что PlatformIO `build_flags` не видны `if()` в CMake. Без этого флага компонент в `EXCLUDE_COMPONENTS`.
- UART1, 115200, 8N2, slave 17, GPIO16/15, без DE. Владелец драйвера — только esp-modbus. `modbus_task::start` не вызывается.
- FC02/03/04/06/16 заменены обработчиком, который зовёт `ModbusRegisterServer::process`. Карта регистров, мьютекс модели, атомарная запись меток и `ui_generation` не дублировались. Fast Modbus в F нет: touch-уведомления в движок не уходят, UART он не трогает.
- Шаблон без Fast Modbus: `wirenboard/templates/panel-template-std.json` (id `lvgl-panel-std`, те же регистры, без `sporadic`). Исходный `panel-template.json` не менялся. `sporadic: true` у Wiren Board включает события Fast Modbus, для F его нет.
- Сборка: `pio run -e latency_f_espmodbus` — pass, flash **765637** байт. Production `pio run -e esp32s3_lcd7_cache64` — pass, flash **694165** байт, в его `build.ninja` нет `espressif__esp-modbus` и `modbus_esp_slave`. Разница flash не равна цене библиотеки: в F ещё включены latency diag, notify sync и runtime stats FreeRTOS. `shared/` не менялся, host-ctest не перегонялся.

## 4. Измерения

Физический замер RX end → TX start, число ошибок на шине и влияние на картинку в этой сессии не выполнялись. Ниже — расчётный пол и то, что логирует прошивка.

Расчёт при 115200 8N2: символ = 11/115200 ≈ 95.5 мкс. Порог конца кадра esp-modbus = 3 символа ≈ **286 мкс** после стоп-бита последнего байта, плюс два переключения задач и `uart_write_bytes`. Ожидаемый порядок проводной задержки — доли миллисекунды … пару миллисекунд, а не 5 или 50 мс кванта опроса своего стека. Это гипотеза до осциллографа.

Что уже пишет прошивка F каждые 5 с, tag `esp_mb`:

- free/min internal heap и SPIRAM;
- счётчики ответов, исключений и FC03;
- `vTaskGetRunTimeStats` (CPU по задачам).

Метрики `latency` для FC02/04/06/16 в F — это время `ModbusRegisterServer::process`, не провод. CRC-ошибки и UART overflow библиотека глотает внутри себя, в наш счётчик они не попадают.

Процедура стенда (одинаковый мастер, 115200 8N2, slave 17):

1. Прошить C: `pio run -t upload -e esp32s3_lcd7_cache64_latency_c` — тот же UI notify, свой UART.
2. Прошить F: `pio run -t upload -e latency_f_espmodbus`. На мастере для F использовать `panel-template-std.json`, иначе WB пошлёт 0x46.
3. Один и тот же набор опросов FC02/03/04/06/16. На линии A/B или дифференциальным пробником: от конца стоп-бита последнего байта запроса до старт-бита ответа.
4. Лог 115200, tag `latency` и `esp_mb`, 30 с простоя и 30 с опроса. Сравнить CPU (`runtime stats`), min heap, число исключений, живость кнопок на экране.
5. Отдельно B/D, если нужен нижний пол своего стека (5 мс), но это уже другой UI-путь.

## 5. Ограничения, которые соблюдены

Production и A–D не переведены на библиотеку. Дисплей, PCLK, cache64, RGB callbacks и LVGL mutex не менялись. Два стека одновременно UART не открывают.