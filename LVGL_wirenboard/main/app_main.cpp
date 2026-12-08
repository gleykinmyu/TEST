#include "app_config.h"
#include "board_driver.hpp"
#include "latency_diag.hpp"
#include "lvgl_button_view.hpp"
#include "lvgl_comm_indicator.hpp"
#include "modbus_uart_task.hpp"
#if defined(APP_MODBUS_ESP_MODBUS_WB) && APP_MODBUS_ESP_MODBUS_WB
#include "modbus_esp_wb_slave.hpp"
#elif defined(APP_MODBUS_ESP_MODBUS) && APP_MODBUS_ESP_MODBUS
#include "modbus_esp_slave.hpp"
#endif
#include "rs485_diag.hpp"
#include "ui_debug_overlay.hpp"
#include "ui_trace.hpp"
#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
#include "ui_sync_notify.hpp"
#endif

#include "display_diag.hpp"
#include "palette.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "button_model.h"

#if BSP_STUB
#include "bsp/esp-bsp.h"
#else
#include "esp_lv_adapter.h"
#endif

static const char* TAG = "app";
static panel::ButtonModel g_model;
static ui::LvglButtonView g_view(g_model);
static ui::CommIndicator g_comm;
#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
static ui::DebugOverlay g_debug_overlay;
#endif

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG && \
    (!defined(APP_DISPLAY_LOCAL_COLOR_BENCH) || APP_DISPLAY_LOCAL_COLOR_BENCH)
/** Runs under esp_lv_adapter_lock so sync_from_model reaches LVGL immediately. */
static bool local_color_bench_tick_locked(panel::ButtonModel& model, ui::LvglButtonView& view) {
    static int64_t last_us = 0;
    static uint8_t next_color = 0;
    const int64_t now = esp_timer_get_time();
    if (now - last_us < 4 * 1000 * 1000) {
        return false;
    }
    last_us = now;
    next_color = static_cast<uint8_t>((next_color + 1) % panel::kPaletteCount);
    ui_trace::note_local_color_write(0, next_color);
    (void)model.set_color(0, next_color);
    return view.sync_from_model();
}
#endif

static bool display_try_lock(const int timeout_ms) {
#if BSP_STUB
    return bsp_display_lock(static_cast<uint32_t>(timeout_ms));
#else
    return esp_lv_adapter_lock(timeout_ms) == ESP_OK;
#endif
}

static void display_unlock() {
#if BSP_STUB
    bsp_display_unlock();
#else
    esp_lv_adapter_unlock();
#endif
}

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
static void sync_ui_generation_locked(uint32_t& last_synced_gen) {
    for (;;) {
        const uint32_t gen = g_model.ui_generation();
        if (gen == last_synced_gen) {
            break;
        }
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        const int64_t sync_start_us = esp_timer_get_time();
#endif
        (void)g_view.sync_from_model();
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::record_us(latency_diag::Metric::UiSyncTotal,
                                esp_timer_get_time() - sync_start_us);
#endif
        last_synced_gen = gen;
    }
}
#endif // APP_LVGL_NOTIFY_SYNC

static void lvgl_ui_task(void*) {
#if BSP_STUB
    // lvgl_port_lock(0) waits forever. Do not pass -1: it overflows pdMS_TO_TICKS.
    const bool locked = bsp_display_lock(0);
#else
    // esp_lv_adapter_lock(-1) waits forever; 0 returns immediately.
    const bool locked = display_try_lock(-1);
#endif
    if (!locked) {
        ESP_LOGE(TAG, "lvgl_ui_task: display lock failed before UI create");
        vTaskDelete(nullptr);
        return;
    }

    lv_obj_t* scr = lv_screen_active();
    g_comm.create(scr);
    g_view.create(scr);
#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
    g_debug_overlay.create(scr);
    ui_trace::reset();
#endif
    display_unlock();
#if !BSP_STUB
    (void)esp_lv_adapter_report_activity();
#endif

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
    ui_sync_notify_register_task(xTaskGetCurrentTaskHandle());
#endif

    uint32_t last_ui_gen = g_model.ui_generation();
    int64_t last_comm_sync_us = 0;
    constexpr int64_t kCommSyncMinUs = 300 * 1000;

    for (;;) {
#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
        display_diag::log_stats_slow();
#endif
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::log_summary_if_due();
#endif

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
        (void)ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(app_config::kLvglSyncIntervalMs));
#else
        vTaskDelay(pdMS_TO_TICKS(app_config::kLvglSyncIntervalMs));
#endif

#if !BSP_STUB
        bool activity_after_unlock = false;
#endif
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        const int64_t lock_wait_start_us = esp_timer_get_time();
#endif
        if (display_try_lock(100)) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
            latency_diag::record_us(latency_diag::Metric::LvglLockWait,
                                    esp_timer_get_time() - lock_wait_start_us);
            const int64_t lock_held_start_us = esp_timer_get_time();
#endif
            const int64_t now_us = esp_timer_get_time();
            bool activity = false;
#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG && \
    (!defined(APP_DISPLAY_LOCAL_COLOR_BENCH) || APP_DISPLAY_LOCAL_COLOR_BENCH)
            activity = local_color_bench_tick_locked(g_model, g_view);
#endif
            if (now_us - last_comm_sync_us >= kCommSyncMinUs) {
                activity = g_comm.sync_state() || activity;
                last_comm_sync_us = now_us;
            }

#if defined(APP_LVGL_NOTIFY_SYNC) && APP_LVGL_NOTIFY_SYNC
            sync_ui_generation_locked(last_ui_gen);
#else
            const uint32_t gen = g_model.ui_generation();
            if (gen != last_ui_gen) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
                const int64_t sync_start_us = esp_timer_get_time();
#endif
                activity = g_view.sync_from_model() || activity;
                last_ui_gen = gen;
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
                latency_diag::record_us(latency_diag::Metric::UiSyncTotal,
                                        esp_timer_get_time() - sync_start_us);
#endif
            }
#endif
#if !BSP_STUB
            activity_after_unlock = activity;
#endif
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
            latency_diag::record_us(latency_diag::Metric::LvglLockHeld,
                                    esp_timer_get_time() - lock_held_start_us);
#endif
            display_unlock();
        } else {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
            latency_diag::inc_lvgl_lock_fail();
#endif
            if (app_config::kRs485DiagEnabled) {
                rs485_diag::inc_lvgl_lock_timeout();
            }
        }
#if !BSP_STUB
        if (activity_after_unlock) {
            (void)esp_lv_adapter_report_activity();
        }
#endif
    }
}

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "LVGL Wiren Board teaching panel");
    ESP_ERROR_CHECK(board::display_init());
#if defined(APP_MODBUS_ESP_MODBUS_WB) && APP_MODBUS_ESP_MODBUS_WB
    modbus_esp_wb_slave::start(g_model);
#elif defined(APP_MODBUS_ESP_MODBUS) && APP_MODBUS_ESP_MODBUS
    modbus_esp_slave::start(g_model);
#else
    ESP_ERROR_CHECK(board::uart_rs485_init());
    modbus_task::start(g_model);
#endif
    xTaskCreatePinnedToCore(lvgl_ui_task, "lvgl_ui", 8192, nullptr, 4, nullptr, 1);
}