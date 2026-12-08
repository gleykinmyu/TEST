#include "board_driver.hpp"

#include "app_config.h"

#include "esp_check.h"
#include "esp_log.h"

#if BSP_STUB
#include "bsp/esp-bsp.h"
#else
#include <cassert>

#include "display_diag.hpp"
#include "esp_lcd_panel_rgb.h"
#include "esp_lcd_touch.h"
#include "esp_lv_adapter.h"
#include "fb_trace.h"
#include "waveshare_rgb_lcd_port.h"
#endif

namespace board {

static const char* TAG = "board";

esp_err_t display_init() {
#if BSP_STUB
    ESP_RETURN_ON_ERROR(bsp_display_start(), TAG, "bsp display");
    bsp_display_backlight_on();
    return ESP_OK;
#else
    const esp_lv_adapter_rotation_t rotation = ESP_LV_ADAPTER_ROTATE_0;
    // DEFAULT_RGB → TRIPLE_PARTIAL (Espressif). Do not use DOUBLE_FULL/DIRECT from ui task:
    // flush waits on the LVGL worker task notification; lv_refr_now() from lvgl_ui_task deadlocks.
    const esp_lv_adapter_tear_avoid_mode_t tear_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_RGB;

    esp_lcd_panel_handle_t panel_handle = nullptr;
    esp_lcd_touch_handle_t touch_handle = nullptr;

    ESP_RETURN_ON_ERROR(
        waveshare_esp32_s3_rgb_lcd_init(tear_mode, rotation, &panel_handle, &touch_handle), TAG,
        "waveshare lcd");
    ESP_RETURN_ON_ERROR(waveshare_rgb_lcd_backlight_on(), TAG, "backlight");

    esp_lv_adapter_config_t adapter_config = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    adapter_config.task_stack_size = 12 * 1024;
    adapter_config.stack_in_psram = true;
    adapter_config.task_core_id = 1;
    ESP_RETURN_ON_ERROR(esp_lv_adapter_init(&adapter_config), TAG, "lv adapter init");

    esp_lv_adapter_display_config_t disp_config = ESP_LV_ADAPTER_DISPLAY_RGB_DEFAULT_CONFIG(
        panel_handle, nullptr, EXAMPLE_LCD_H_RES, EXAMPLE_LCD_V_RES, rotation);
    disp_config.tear_avoid_mode = tear_mode;
    disp_config.profile.use_psram = true;

    lv_display_t* disp = esp_lv_adapter_register_display(&disp_config);
    assert(disp != nullptr);

    if (touch_handle != nullptr) {
        esp_lv_adapter_touch_config_t touch_config =
            ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(disp, touch_handle);
        lv_indev_t* touch = esp_lv_adapter_register_touch(&touch_config);
        assert(touch != nullptr);
    }

    ESP_RETURN_ON_ERROR(esp_lv_adapter_start(), TAG, "lv adapter start");

    void* rgb_fb0 = nullptr;
    void* rgb_fb1 = nullptr;
    void* rgb_fb2 = nullptr;
    if (esp_lcd_rgb_panel_get_frame_buffer(panel_handle, 3, &rgb_fb0, &rgb_fb1, &rgb_fb2) == ESP_OK) {
        fb_trace_register_panel_fbs(rgb_fb0, rgb_fb1, rgb_fb2);
    }

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
    // повторный register_event_callbacks заменяет on_frame_buf_complete адаптера.
    display_diag::attach_lvgl_display(disp);
    ESP_LOGI(TAG, "display diag: LV_EVENT_REFR_READY hook");
#endif

    ESP_LOGI(TAG, "Waveshare RGB LCD + esp_lv_adapter ready PCLK=%d Hz bounce_px=%d",
             EXAMPLE_LCD_PIXEL_CLOCK_HZ, EXAMPLE_RGB_BOUNCE_BUFFER_SIZE_PX);
    return ESP_OK;
#endif
}

} // namespace board