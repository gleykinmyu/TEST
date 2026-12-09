#include "app_config.h"
#include "mb/test_regs.h"

#include "board_driver.hpp"
#include "mb/modbus_slave.hpp"
#include "ui/button.hpp"
#include "ui/lvgl_comm_indicator.hpp"

#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <array>
#include <cstdint>

static const char* TAG = "app";
static ui::CommIndicator g_comm;

static bool display_try_lock(const int timeout_ms) {
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
}

static void display_unlock() {
    esp_lv_adapter_unlock();
}

static void button_grid_rect(const size_t index, int32_t& x, int32_t& y, int32_t& w, int32_t& h) {
    static constexpr int cols = 3;
    static constexpr int rows = 2;
    static constexpr int pad = 12;
    const int content_h = board::kDisplayHeight - app_config::kCommBarHeight;
    const int bw = (board::kDisplayWidth - pad * (cols + 1)) / cols;
    const int bh = (content_h - pad * (rows + 1)) / rows;
    const int col = static_cast<int>(index) % cols;
    const int row = static_cast<int>(index) / cols;
    w = bw;
    h = bh;
    x = pad + col * (bw + pad);
    y = app_config::kCommBarHeight + pad + row * (bh + pad);
}

static void lvgl_ui_task(void*) {
    const bool locked = display_try_lock(-1);
    if (!locked) {
        ESP_LOGE(TAG, "lvgl_ui_task: display lock failed before UI create");
        vTaskDelete(nullptr);
        return;
    }

    modbus_slave::set_ui_task(xTaskGetCurrentTaskHandle());
    const panel::ButtonView btn_view = panel::test_regs_button_view();

    lv_obj_t* scr = lv_screen_active();
    g_comm.create(scr, board::kDisplayWidth, app_config::kCommBarHeight);

    std::array<Button, panel::kButtonCount> buttons{
        Button{btn_view, 0}, Button{btn_view, 1}, Button{btn_view, 2},
        Button{btn_view, 3}, Button{btn_view, 4}, Button{btn_view, 5},
    };
    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        int32_t x = 0;
        int32_t y = 0;
        int32_t w = 0;
        int32_t h = 0;
        button_grid_rect(i, x, y, w, h);
        buttons[i].create(scr, x, y, w, h);
        buttons[i].apply_all();
    }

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

        const panel::ButtonView bv = panel::test_regs_button_view();
        const bool ui_dirty = panel::any(*bv.dirty);

        const int64_t now_us = esp_timer_get_time();
        const bool comm_due = (now_us - last_comm_sync_us) >= kCommSyncMinUs;
        if (!ui_dirty && !comm_due) {
            continue;
        }

        if (display_try_lock(100)) {
            bool activity = false;
            panel::ButtonDirtySnapshot snap{};
            if (ui_dirty) {
                snap = panel::take(*bv.dirty);
            }
            if (comm_due) {
                activity = g_comm.sync_state(kWbTimeoutUs) || activity;
                last_comm_sync_us = now_us;
            }
            for (size_t i = 0; i < panel::kButtonCount; ++i) {
                buttons[i].apply(snap);
            }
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
    ESP_LOGI(TAG, "LVGL Wiren Board teaching panel");

    static panel::RegisterMap g_map{};
    panel::test_regs_init(static_cast<uint32_t>(esp_random()));
    if (!panel::test_regs_build_map(g_map)) {
        ESP_LOGE(TAG, "test_regs_build_map failed");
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