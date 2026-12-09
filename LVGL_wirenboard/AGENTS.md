# AGENTS.md — LVGL_wirenboard

Панель ESP32-S3 (LVGL) — Modbus RTU slave для контроллера Wiren Board. Общий код в `main/common`, примеры прошивки в `main/example_test` и `main/example_mech`, шаблоны и правила WB в `wirenboard/`.

## Сборка и проверки
- Прошивка: `pio run -e esp32s3_lcd7_cache64` (example_test) и `pio run -e esp32s3_lcd7_mech` (example_mech). Собирать env строго по очереди, не параллельно.
- Host-тесты: `cmake -S tests -B tests/build -G Ninja -DCMAKE_CXX_COMPILER=g++`, `cmake --build tests/build`, `ctest --test-dir tests/build --output-on-failure`. Если cmake/ninja нет в PATH — взять из `C:\.platformio\packages\` (`tool-cmake\bin`, `tool-ninja`).
- Не менять дисплейный тракт, UART/RTU-параметры, `platformio.ini`, `sdkconfig*` и версии компонентов без явной задачи.

## Шаблоны Wiren Board (`wirenboard/templates/`)
- При каждой правке файла шаблона в конец имени файла дописывается номер правки: `config-<Name>-r<N>.json` (следующая правка — `N+1`; новый шаблон начинается с `-r1`). Старый файл переименовывается (не копируется), чтобы в репозитории была одна актуальная правка.
- Тот же суффикс `-r<N>` дописывается в `device_type` и в `title`, чтобы на контроллере правки шаблона различались и не конфликтовали.
- Шаблон должен совпадать с картой регистров примера (`docs/register_map.md`). При изменении карты увеличивать `map_version` в прошивке.
- ESP-Modbus не объединяет соседние дескрипторы, а wb-mqtt-serial склеивает соседние адреса в один запрос: области разных банков одного типа должны разделяться промежутком (это проверяется при регистрации).

## Прочее
- Commit/push — только по согласованию с пользователем.
