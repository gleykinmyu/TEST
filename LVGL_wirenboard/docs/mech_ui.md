# UI example_mech

Экран **`ui::MechScreen`** (алиас `MechanicalControlScreen`) — `main/example_mech/ui/mech_screen.{h,cpp}`. Подключается через `UiApp` в `ui_task_start`; периодический **`tick`** обновляет связь с WB и отслеживание команд.

## Раскладка

- **800×480**, контент над нижней полосой статуса (`ui_config::kCommBarHeight`).
- **3** вкладки (`TabNavigation`): **БЛОК 1**, **БЛОК 2**, **ШТАНКЕТЫ** — контейнеры `BlockTab`.
- **11** карточек **`MotorCard`** (**120×340** px, `mech_layout.h`): моторы **0..5** / **6..7** / **8..10** на вкладках 0 / 1 / 2.
- **5** виджетов **`BlockPowerControl`** (вкл/выкл питания блоков **0..4**).
- В карточке: кнопки ВВЕРХ/ВНИЗ, индикаторы концевиков (`MotorLimitStatus` / LED из `MechModel`).

Имена на экране: Л1–Л8, Ш1–Ш3 (`mech_screen.cpp`).

## Классы (`main/example_mech/ui/`)

| Класс | Назначение |
|-------|------------|
| `MechScreen` | Сборка экрана, вкладки, `update` / `dirty` / `tick` |
| `TabNavigation` | Переключение вкладок |
| `BlockTab` | Область контента вкладки |
| `BlockHeader` | Заголовок блока на вкладке |
| `MotorCard` | Один механизм: две кнопки + концевики |
| `MotorLimitStatus` | Отображение пары концевых LED |
| `BlockPowerControl` | Пара кнопок ВКЛ/ВЫКЛ блока + LED питания |
| `GlobalStatusBar` | Низ экрана: `CommIndicator` + Modbus `status_text` (справа); overlay ошибки ack |
| `CommandAckTracker` | Ожидание реакции ПЛК на команду (**2000 ms**, `kCommandAckTimeoutMs`) |
| `mech_layout.h` | Размеры и координаты |

Общие виджеты регистров — `main/common/ui/button/`, `led/`.

## Взаимодействие с регистрами

- Индексы кнопок и LED — `mech_model.h` (`motor_up_btn`, `block_on_btn`, `motor_limit_up_led`, …); карта PDU — [register_map.md](register_map.md).
- **Тач:** под `RegGuard` выставляются `Pressed` и растёт `ClickCounter`; затем `notify_ui()`.
- **Отображение кнопки:** `Enabled`, **`Color` и `Text` только из holding** (запись с ПЛК / WB). Локальный тач не подменяет цвет подтверждения.
- **`CommandAckTracker`:** после нажатия ждёт изменения holding со стороны мастера (или тайм-аут); при ошибке текст в `GlobalStatusBar`.
- **`MechScreen::tick`:** `GlobalStatusBar::sync_comm` (тайм-аут WB **3 s**) + `CommandAckTracker::poll`.

## См. также

- [architecture.md](architecture.md) — `ui_task`, задачи, Modbus → UI
- [display.md](display.md) — RGB/LVGL, нижний статус-бар
- [hw_test_plan.md](hw_test_plan.md) — проверки M* на железе