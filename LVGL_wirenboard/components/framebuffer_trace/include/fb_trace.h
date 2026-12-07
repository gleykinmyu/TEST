#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Ring/trace for framebuffer lifetime (APP_DISPLAY_DIAG). All record_* are ISR-safe
 * (atomics only). No printf in hot paths.
 */

void fb_trace_reset(void);

/** Call once after esp_lcd_new_rgb_panel; maps pointers to ids 0..2. */
void fb_trace_register_panel_fbs(void* fb0, void* fb1, void* fb2);

uint8_t fb_trace_ptr_id(const void* ptr);

void fb_trace_note_frame_partial_begin(const void* draw_fb);
void fb_trace_note_frame_last_compose(const void* draw_fb, const void* disp_fb);
void fb_trace_note_blit_submitted(const void* draw_fb);
void fb_trace_note_pipeline_mark_busy(const void* buf);
void fb_trace_note_pipeline_no_next(const void* draw_fb, const void* disp_fb);
void fb_trace_note_pipeline_swap(const void* new_disp_fb, const void* new_draw_fb);

/** esp_lvgl_adapter: busy buffer returned to empty pool (VSYNC ISR in adapter). */
void fb_trace_note_adapter_pool_release_isr(const void* released_fb);

/** ESP-IDF: entire frame copied from panel FB through bounce path (not underrun). */
void fb_trace_note_rgb_bounce_frame_finish_isr(void);

uint32_t fb_trace_last_flush_us(void);
uint32_t fb_trace_blit_count(void);
uint32_t fb_trace_no_next_count(void);
uint32_t fb_trace_rewrite_suspect_count(void);
uint32_t fb_trace_adapter_release_count(void);
uint32_t fb_trace_bounce_finish_count(void);

uint8_t fb_trace_last_blit_fb_id(void);
uint8_t fb_trace_last_draw_write_fb_id(void);
uint8_t fb_trace_last_busy_fb_id(void);

/** Slow path: ESP_LOGI summary (not from ISR). */
void fb_trace_log_summary(const char* tag);

#ifdef __cplusplus
}
#endif