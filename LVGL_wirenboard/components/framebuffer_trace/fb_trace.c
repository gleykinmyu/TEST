#include "fb_trace.h"

#include <stdatomic.h>
#include <stdint.h>
#include <string.h>

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG

#include "esp_timer.h"
#include "esp_log.h"

static void* s_panel_fbs[3];
static uint8_t s_panel_fb_count;

static _Atomic uint32_t s_last_flush_us;
static _Atomic uint32_t s_blit_count;
static _Atomic uint32_t s_no_next_count;
static _Atomic uint32_t s_rewrite_suspect;
static _Atomic uint32_t s_adapter_release_count;
static _Atomic uint32_t s_bounce_finish_count;

static _Atomic uint8_t s_last_blit_fb_id;
static _Atomic uint8_t s_last_draw_write_fb_id;
static _Atomic uint8_t s_last_busy_fb_id;

/** Bitmask: fb id 0..2 currently in adapter busy_list (heuristic). */
static _Atomic uint8_t s_busy_mask;

static _Atomic uint8_t s_in_frame_partial;

uint8_t fb_trace_ptr_id(const void* ptr) {
    if (ptr == NULL) {
        return 0xFF;
    }
    for (uint8_t i = 0; i < s_panel_fb_count && i < 3; ++i) {
        if (s_panel_fbs[i] == ptr) {
            return i;
        }
    }
    return (uint8_t)(((uintptr_t)ptr >> 12) & 0x0F);
}

void fb_trace_reset(void) {
    atomic_store(&s_last_flush_us, 0);
    atomic_store(&s_blit_count, 0);
    atomic_store(&s_no_next_count, 0);
    atomic_store(&s_rewrite_suspect, 0);
    atomic_store(&s_adapter_release_count, 0);
    atomic_store(&s_bounce_finish_count, 0);
    atomic_store(&s_last_blit_fb_id, 0xFF);
    atomic_store(&s_last_draw_write_fb_id, 0xFF);
    atomic_store(&s_last_busy_fb_id, 0xFF);
    atomic_store(&s_busy_mask, 0);
    atomic_store(&s_in_frame_partial, 0);
}

void fb_trace_register_panel_fbs(void* fb0, void* fb1, void* fb2) {
    s_panel_fbs[0] = fb0;
    s_panel_fbs[1] = fb1;
    s_panel_fbs[2] = fb2;
    s_panel_fb_count = (fb0 && fb1 && fb2) ? 3 : ((fb0 && fb1) ? 2 : (fb0 ? 1 : 0));
    fb_trace_reset();
}

static void note_rewrite_if_busy(const uint8_t fb_id) {
    if (fb_id >= 3) {
        return;
    }
    const uint8_t mask = atomic_load(&s_busy_mask);
    if (mask & (uint8_t)(1u << fb_id)) {
        atomic_fetch_add(&s_rewrite_suspect, 1);
    }
}

void fb_trace_note_frame_partial_begin(const void* draw_fb) {
    const uint8_t id = fb_trace_ptr_id(draw_fb);
    if (atomic_exchange(&s_in_frame_partial, 1) == 0) {
        atomic_store(&s_last_draw_write_fb_id, id);
        note_rewrite_if_busy(id);
    }
}

void fb_trace_note_frame_last_compose(const void* draw_fb, const void* disp_fb) {
    (void)disp_fb;
    const uint8_t id = fb_trace_ptr_id(draw_fb);
    atomic_store(&s_last_draw_write_fb_id, id);
    note_rewrite_if_busy(id);
}

void fb_trace_note_blit_submitted(const void* draw_fb) {
    const uint8_t id = fb_trace_ptr_id(draw_fb);
    atomic_store(&s_last_blit_fb_id, id);
    atomic_store(&s_last_flush_us, (uint32_t)esp_timer_get_time());
    atomic_fetch_add(&s_blit_count, 1);
    atomic_store(&s_in_frame_partial, 0);
}

void fb_trace_note_pipeline_mark_busy(const void* buf) {
    const uint8_t id = fb_trace_ptr_id(buf);
    atomic_store(&s_last_busy_fb_id, id);
    if (id < 3) {
        uint8_t mask = atomic_load(&s_busy_mask);
        mask |= (uint8_t)(1u << id);
        atomic_store(&s_busy_mask, mask);
    }
}

void fb_trace_note_pipeline_no_next(const void* draw_fb, const void* disp_fb) {
    (void)draw_fb;
    (void)disp_fb;
    atomic_fetch_add(&s_no_next_count, 1);
}

void fb_trace_note_pipeline_swap(const void* new_disp_fb, const void* new_draw_fb) {
    (void)new_disp_fb;
    atomic_store(&s_last_draw_write_fb_id, fb_trace_ptr_id(new_draw_fb));
}

void fb_trace_note_adapter_pool_release_isr(const void* released_fb) {
    atomic_fetch_add(&s_adapter_release_count, 1);
    const uint8_t id = fb_trace_ptr_id(released_fb);
    if (id < 3) {
        uint8_t mask = atomic_load(&s_busy_mask);
        mask = (uint8_t)(mask & ~(uint8_t)(1u << id));
        atomic_store(&s_busy_mask, mask);
    }
}

void fb_trace_note_rgb_bounce_frame_finish_isr(void) {
    atomic_fetch_add(&s_bounce_finish_count, 1);
}

uint32_t fb_trace_last_flush_us(void) {
    return atomic_load(&s_last_flush_us);
}

uint32_t fb_trace_blit_count(void) {
    return atomic_load(&s_blit_count);
}

uint32_t fb_trace_no_next_count(void) {
    return atomic_load(&s_no_next_count);
}

uint32_t fb_trace_rewrite_suspect_count(void) {
    return atomic_load(&s_rewrite_suspect);
}

uint32_t fb_trace_adapter_release_count(void) {
    return atomic_load(&s_adapter_release_count);
}

uint32_t fb_trace_bounce_finish_count(void) {
    return atomic_load(&s_bounce_finish_count);
}

uint8_t fb_trace_last_blit_fb_id(void) {
    return atomic_load(&s_last_blit_fb_id);
}

uint8_t fb_trace_last_draw_write_fb_id(void) {
    return atomic_load(&s_last_draw_write_fb_id);
}

uint8_t fb_trace_last_busy_fb_id(void) {
    return atomic_load(&s_last_busy_fb_id);
}

void fb_trace_log_summary(const char* tag) {
    ESP_LOGI(tag,
             "fb blit=%lu no_next=%lu rewrite_suspect=%lu adapter_rel=%lu bounce_done=%lu "
             "last_blit_fb=%u last_write_fb=%u last_busy_fb=%u last_flush_us=%lu",
             (unsigned long)fb_trace_blit_count(), (unsigned long)fb_trace_no_next_count(),
             (unsigned long)fb_trace_rewrite_suspect_count(),
             (unsigned long)fb_trace_adapter_release_count(),
             (unsigned long)fb_trace_bounce_finish_count(),
             (unsigned)fb_trace_last_blit_fb_id(), (unsigned)fb_trace_last_draw_write_fb_id(),
             (unsigned)fb_trace_last_busy_fb_id(), (unsigned long)fb_trace_last_flush_us());
}

#else

void fb_trace_reset(void) {}
void fb_trace_register_panel_fbs(void* fb0, void* fb1, void* fb2) {
    (void)fb0;
    (void)fb1;
    (void)fb2;
}
uint8_t fb_trace_ptr_id(const void* ptr) {
    (void)ptr;
    return 0xFF;
}
void fb_trace_note_frame_partial_begin(const void* draw_fb) {
    (void)draw_fb;
}
void fb_trace_note_frame_last_compose(const void* draw_fb, const void* disp_fb) {
    (void)draw_fb;
    (void)disp_fb;
}
void fb_trace_note_blit_submitted(const void* draw_fb) {
    (void)draw_fb;
}
void fb_trace_note_pipeline_mark_busy(const void* buf) {
    (void)buf;
}
void fb_trace_note_pipeline_no_next(const void* draw_fb, const void* disp_fb) {
    (void)draw_fb;
    (void)disp_fb;
}
void fb_trace_note_pipeline_swap(const void* new_disp_fb, const void* new_draw_fb) {
    (void)new_disp_fb;
    (void)new_draw_fb;
}
void fb_trace_note_adapter_pool_release_isr(const void* released_fb) {
    (void)released_fb;
}
void fb_trace_note_rgb_bounce_frame_finish_isr(void) {}
uint32_t fb_trace_last_flush_us(void) {
    return 0;
}
uint32_t fb_trace_blit_count(void) {
    return 0;
}
uint32_t fb_trace_no_next_count(void) {
    return 0;
}
uint32_t fb_trace_rewrite_suspect_count(void) {
    return 0;
}
uint32_t fb_trace_adapter_release_count(void) {
    return 0;
}
uint32_t fb_trace_bounce_finish_count(void) {
    return 0;
}
uint8_t fb_trace_last_blit_fb_id(void) {
    return 0xFF;
}
uint8_t fb_trace_last_draw_write_fb_id(void) {
    return 0xFF;
}
uint8_t fb_trace_last_busy_fb_id(void) {
    return 0xFF;
}
void fb_trace_log_summary(const char* tag) {
    (void)tag;
}

#endif