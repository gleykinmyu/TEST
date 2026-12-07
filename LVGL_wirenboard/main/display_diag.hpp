#pragma once

#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
#include "lvgl.h"

namespace display_diag {

esp_err_t install_rgb_panel_hooks(esp_lcd_panel_handle_t panel);
void attach_lvgl_display(lv_display_t* disp);
void log_stats_slow();

} // namespace display_diag