#pragma once

#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Minimal API surface compatible with Waveshare LVGL demos.
esp_err_t bsp_display_start(void);
lv_display_t* bsp_display_get(void);
bool bsp_display_lock(uint32_t timeout_ms);
void bsp_display_unlock(void);
esp_err_t bsp_display_backlight_on(void);

#ifdef __cplusplus
}
#endif