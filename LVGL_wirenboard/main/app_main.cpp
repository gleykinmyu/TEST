#include "app_config.h"
#include "board_driver.hpp"
#include "lvgl_comm_indicator.hpp"
#include "modbus_device.hpp"
#include "modbus_map.h"
#include "widgets/button.hpp"

#include "esp_log.h"
#include "esp_lv_adapter.h"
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
    const int content_h = app_config::kDisplayHeight - app_config::kCommBarHeight;
    const int bw = (app_config::kDisplayWidth - pad * (cols + 1)) / cols;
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

    modbus_device::set_ui_task(xTaskGetCurrentTaskHandle());
    panel::Registers& regs = modbus_device::registers();

    lv_obj_t* scr = lv_screen_active();
    g_comm.create(scr);

    std::array<Button, panel::kButtonCount> buttons{
        Button{regs, 0}, Button{regs, 1}, Button{regs, 2},
        Button{regs, 3}, Button{regs, 4}, Button{regs, 5},
    };
    for (size_t i = 0; i < panel::kButtonCount; ++i) {
        int32_t x = 0;
        int32_t y = 0;
        int32_t w = 0;
        int32_t h = 0;
        button_grid_rect(i, x, y, w, h);
        buttons[i].create(scr, x, y, w, h);
        buttons[i].apply(panel::kDirtyAll);
    }

    display_unlock();
    (void)esp_lv_adapter_report_activity();

    int64_t last_comm_sync_us = 0;
    constexpr int64_t kCommSyncMinUs = 300 * 1000;

    for (;;) {
        uint32_t dirty = 0;
        (void)xTaskNotifyWait(0, UINT32_MAX, &dirty, pdMS_TO_TICKS(app_config::kLvglSyncIntervalMs));

        const int64_t now_us = esp_timer_get_time();
        const bool comm_due = (now_us - last_comm_sync_us) >= kCommSyncMinUs;
        if (dirty == 0 && !comm_due) {
            continue;
        }

        if (display_try_lock(100)) {
            bool activity = false;
            if (comm_due) {
                activity = g_comm.sync_state() || activity;
                last_comm_sync_us = now_us;
            }
            for (size_t i = 0; i < panel::kButtonCount; ++i) {
                buttons[i].apply(dirty);
            }
            display_unlock();
            if (activity) {
                (void)esp_lv_adapter_report_activity();
            }
        } else if (dirty != 0) {
            xTaskNotify(xTaskGetCurrentTaskHandle(), dirty, eSetBits);
        }
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "LVGL Wiren Board teaching panel");
    ESP_ERROR_CHECK(board::display_init());
    modbus_device::start();
    if (xTaskCreatePinnedToCore(lvgl_ui_task, "lvgl_ui", 8192, nullptr, 4, nullptr, 1) !=
        pdPASS) {
        ESP_LOGE(TAG, "xTaskCreatePinnedToCore(lvgl_ui) failed");
        abort();
    }
}