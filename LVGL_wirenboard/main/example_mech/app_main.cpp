#include "app_config.h"
#include "mb/mech_regs.h"

#include "board_driver.hpp"
#include "mb/modbus_slave.hpp"
#include "ui/button.hpp"
#include "ui/label.hpp"
#include "ui/led.hpp"
#include "ui/lvgl_comm_indicator.hpp"

#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cstdint>

static const char* TAG = "app_mech";
static ui::CommIndicator g_comm;

static bool display_try_lock(const int timeout_ms) {
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
}

static void display_unlock() {
    esp_lv_adapter_unlock();
}

static void create_mech_card(lv_obj_t* parent, int32_t x, int32_t y, int32_t card_w, int32_t card_h,
                             Label& title, Button& up, Button& down, Led& led_up, Led& led_down) {
    lv_obj_t* card = lv_obj_create(parent);
    lv_obj_set_size(card, card_w, card_h);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_style_pad_all(card, 12, 0);

    const int32_t title_h = 36;
    const int32_t btn_h = 80;
    const int32_t btn_w = card_w - 24 - 48;
    const int32_t led_s = 32;
    const int32_t gap = 16;

    title.create(card, 0, 0, card_w - 24, title_h);

    const int32_t btn_x = 0;
    up.create(card, btn_x, title_h + gap, btn_w, btn_h);
    led_up.create(card, btn_x + btn_w + 12, title_h + gap + (btn_h - led_s) / 2, led_s);

    const int32_t down_y = title_h + gap + btn_h + gap;
    down.create(card, btn_x, down_y, btn_w, btn_h);
    led_down.create(card, btn_x + btn_w + 12, down_y + (btn_h - led_s) / 2, led_s);
}

static void lvgl_ui_task(void*) {
    const bool locked = display_try_lock(-1);
    if (!locked) {
        ESP_LOGE(TAG, "lvgl_ui_task: display lock failed before UI create");
        vTaskDelete(nullptr);
        return;
    }

    modbus_slave::set_ui_task(xTaskGetCurrentTaskHandle());

    panel::ButtonBank<4>& buttons = panel::mech_buttons();
    panel::LabelBank<2>& labels = panel::mech_labels();
    panel::LedBank<4>& leds = panel::mech_leds();

    lv_obj_t* scr = lv_screen_active();
    g_comm.create(scr, board::kDisplayWidth, app_config::kCommBarHeight);

    constexpr int32_t content_y = app_config::kCommBarHeight;
    constexpr int32_t content_h = board::kDisplayHeight - content_y;
    constexpr int32_t pad = 16;
    constexpr int32_t card_w = (board::kDisplayWidth - pad * 3) / 2;
    constexpr int32_t card_h = content_h - pad * 2;

    Label title0(labels, 0);
    Label title1(labels, 1);
    Button up0(buttons, 0);
    Button down0(buttons, 1);
    Led led_up0(leds, 0);
    Led led_down0(leds, 1);
    Button up1(buttons, 2);
    Button down1(buttons, 3);
    Led led_up1(leds, 2);
    Led led_down1(leds, 3);

    create_mech_card(scr, pad, content_y + pad, card_w, card_h, title0, up0, down0, led_up0,
                     led_down0);
    create_mech_card(scr, pad * 2 + card_w, content_y + pad, card_w, card_h, title1, up1, down1,
                     led_up1, led_down1);

    title0.apply_all();
    title1.apply_all();
    up0.apply_all();
    down0.apply_all();
    up1.apply_all();
    down1.apply_all();
    led_up0.apply_all();
    led_down0.apply_all();
    led_up1.apply_all();
    led_down1.apply_all();

    display_unlock();
    (void)esp_lv_adapter_report_activity();

    int64_t last_comm_sync_us = 0;
    constexpr int64_t kCommSyncMinUs = 300 * 1000;
    const int64_t kWbTimeoutUs =
        static_cast<int64_t>(app_config::kWbCommTimeoutMs) * 1000;

    for (;;) {
        uint32_t notify_bits = 0;
        (void)xTaskNotifyWait(0, UINT32_MAX, &notify_bits,
                              pdMS_TO_TICKS(app_config::kLvglSyncIntervalMs));

        const bool ui_dirty = panel::any(buttons.dirty) || panel::any(labels.dirty) ||
                              panel::any(leds.dirty);

        const int64_t now_us = esp_timer_get_time();
        const bool comm_due = (now_us - last_comm_sync_us) >= kCommSyncMinUs;
        if (!ui_dirty && !comm_due) {
            continue;
        }

        if (display_try_lock(100)) {
            bool activity = false;
            panel::ButtonDirtySnapshot btn_snap{};
            panel::LabelDirtySnapshot lbl_snap{};
            panel::LedDirtySnapshot led_snap{};
            if (ui_dirty) {
                btn_snap = panel::take(buttons.dirty);
                lbl_snap = panel::take(labels.dirty);
                led_snap = panel::take(leds.dirty);
            }
            if (comm_due) {
                activity = g_comm.sync_state(kWbTimeoutUs) || activity;
                last_comm_sync_us = now_us;
            }

            up0.apply(btn_snap);
            down0.apply(btn_snap);
            up1.apply(btn_snap);
            down1.apply(btn_snap);
            title0.apply(lbl_snap);
            title1.apply(lbl_snap);
            led_up0.apply(led_snap);
            led_down0.apply(led_snap);
            led_up1.apply(led_snap);
            led_down1.apply(led_snap);

            display_unlock();
            if (activity) {
                (void)esp_lv_adapter_report_activity();
            }
        } else if (ui_dirty) {
            xTaskNotify(xTaskGetCurrentTaskHandle(), 1, eSetBits);
        }
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "LVGL Wiren Board mechanism panel");

    static panel::RegisterMap g_map{};
    panel::mech_regs_init(static_cast<uint32_t>(esp_random()));
    if (!panel::mech_regs_build_map(g_map)) {
        ESP_LOGE(TAG, "mech_regs_build_map failed");
        abort();
    }

    ESP_ERROR_CHECK(board::display_init());

    const modbus_slave::SlaveConfig mb_cfg{
        app_config::kModbusSlaveId,
        board::kRs485Uart,
        app_config::kUartBaud,
        app_config::kUartDataBits,
        app_config::kUartParity,
        app_config::kUartStopBits,
        board::kRs485TxGpio,
        board::kRs485RxGpio,
    };
    modbus_slave::start(mb_cfg, g_map);

    if (xTaskCreatePinnedToCore(lvgl_ui_task, "lvgl_ui", 8192, nullptr, 4, nullptr, 1) !=
        pdPASS) {
        ESP_LOGE(TAG, "xTaskCreatePinnedToCore(lvgl_ui) failed");
        abort();
    }
}