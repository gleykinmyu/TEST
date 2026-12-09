#include "ui/ui_task.h"

#include "board_driver.hpp"
#include "mb/modbus.hpp"
#include "ui/lvgl_comm_indicator.hpp"
#include "ui/ui_config.h"

#include "esp_log.h"
#include "esp_lv_adapter.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <cstdint>

namespace {

static const char* TAG = "ui_task";
static ui::CommIndicator g_comm;

static bool display_try_lock(const int timeout_ms) {
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
}

static void display_unlock() {
    esp_lv_adapter_unlock();
}

struct UiTaskCtx {
    const ui::UiApp* app;
    panel::Modbus* modbus;
};

static void lvgl_ui_task(void* arg) {
    auto* ctx = static_cast<UiTaskCtx*>(arg);
    if (ctx == nullptr || ctx->app == nullptr || ctx->modbus == nullptr ||
        ctx->app->ctx == nullptr || ctx->app->build == nullptr || ctx->app->update == nullptr ||
        ctx->app->dirty == nullptr) {
        ESP_LOGE(TAG, "invalid UiApp");
        vTaskDelete(nullptr);
        return;
    }
    const ui::UiApp* app = ctx->app;

    if (!display_try_lock(-1)) {
        ESP_LOGE(TAG, "display lock failed before UI create");
        vTaskDelete(nullptr);
        return;
    }

    ctx->modbus->set_ui_task(xTaskGetCurrentTaskHandle());

    lv_obj_t* scr = lv_screen_active();
    g_comm.create(scr, board::kDisplayWidth, ui_config::kCommBarHeight);
    app->build(app->ctx, scr);
    app->update(app->ctx);

    display_unlock();
    (void)esp_lv_adapter_report_activity();

    int64_t last_comm_sync_us = 0;
    const int64_t kWbTimeoutUs = static_cast<int64_t>(ui_config::kWbCommTimeoutMs) * 1000;

    for (;;) {
        uint32_t notify_bits = 0;
        (void)xTaskNotifyWait(0, UINT32_MAX, &notify_bits,
                              pdMS_TO_TICKS(ui_config::kLvglSyncIntervalMs));

        const bool ui_dirty = app->dirty(app->ctx);

        const int64_t now_us = esp_timer_get_time();
        const bool comm_due = (now_us - last_comm_sync_us) >= ui_config::kCommSyncMinUs;
        if (!ui_dirty && !comm_due) {
            continue;
        }

        if (display_try_lock(100)) {
            bool activity = false;
            if (ui_dirty) {
                app->update(app->ctx);
            }
            if (comm_due) {
                activity = g_comm.sync_state(kWbTimeoutUs) || activity;
                last_comm_sync_us = now_us;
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

} // namespace

namespace ui {

void ui_task_start(const UiApp& app, panel::Modbus& modbus) {
    static UiApp app_storage = app;
    static UiTaskCtx ctx{&app_storage, &modbus};

    if (xTaskCreatePinnedToCore(lvgl_ui_task, "lvgl_ui", 8192, &ctx, 4, nullptr, 1) != pdPASS) {
        ESP_LOGE(TAG, "xTaskCreatePinnedToCore(lvgl_ui) failed");
        abort();
    }
}

} // namespace ui