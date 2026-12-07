#include "display_diag.hpp"

#include "fb_trace.h"
#include "ui_trace.hpp"

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG

#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"

namespace display_diag {
namespace {

static const char* TAG = "display_diag";

bool IRAM_ATTR on_vsync_cb(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*,
                           void*) {
    ui_trace::on_vsync_isr();
    return false;
}

/** Full frame copied from panel FB via bounce DMA (IDF esp_lcd_panel_rgb.c EOF path). */
bool IRAM_ATTR on_bounce_frame_finish_cb(esp_lcd_panel_handle_t,
                                         const esp_lcd_rgb_panel_event_data_t*,
                                         void*) {
    fb_trace_note_rgb_bounce_frame_finish_isr();
    return false;
}

void on_refr_ready_cb(lv_event_t* e) {
    if (lv_event_get_code(e) != LV_EVENT_REFR_READY) {
        return;
    }
    ui_trace::on_refr_ready();
}

int64_t s_last_log_us = 0;

} // namespace

esp_err_t install_rgb_panel_hooks(esp_lcd_panel_handle_t panel) {
    esp_lcd_rgb_panel_event_callbacks_t cbs{};
    cbs.on_vsync = on_vsync_cb;
    cbs.on_bounce_frame_finish = on_bounce_frame_finish_cb;
    return esp_lcd_rgb_panel_register_event_callbacks(panel, &cbs, nullptr);
}

void attach_lvgl_display(lv_display_t* disp) {
    if (disp == nullptr) {
        return;
    }
    lv_display_add_event_cb(disp, on_refr_ready_cb, LV_EVENT_REFR_READY, nullptr);
}

void log_stats_slow() {
    const int64_t now = esp_timer_get_time();
    if (now - s_last_log_us < 2 * 1000 * 1000) {
        return;
    }
    s_last_log_us = now;
    fb_trace_log_summary(TAG);
    ESP_LOGI(TAG,
             "ui vsync=%lu refr=%lu last_refr_us=%lu last_vsync_us=%lu "
             "last_local_color_us=%lu last_modbus_color_us=%lu",
             static_cast<unsigned long>(ui_trace::vsync_count()),
             static_cast<unsigned long>(ui_trace::refr_ready_count()),
             static_cast<unsigned long>(ui_trace::last_refr_ready_us()),
             static_cast<unsigned long>(ui_trace::last_vsync_us()),
             static_cast<unsigned long>(ui_trace::last_local_color_us()),
             static_cast<unsigned long>(ui_trace::last_modbus_color_us()));
}

} // namespace display_diag

#else

namespace display_diag {

esp_err_t install_rgb_panel_hooks(esp_lcd_panel_handle_t) {
    return ESP_OK;
}

void attach_lvgl_display(lv_display_t*) {}

void log_stats_slow() {}

} // namespace display_diag

#endif