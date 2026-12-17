#include "tab_navigation.h"

LV_FONT_DECLARE(lv_font_panel_ui_20);

namespace ui {

namespace {

constexpr const char* kTabTitles[] = {"БЛОК 1", "БЛОК 2", "ШТАНКЕТЫ"};

void style_tab_btn(lv_obj_t* btn, const bool active) {
    lv_obj_set_style_bg_color(btn, lv_color_hex(active ? 0x3D5AFE : 0x404550), 0);
    lv_obj_set_style_radius(btn, 4, 0);
    lv_obj_set_style_border_width(btn, 0, 0);
}

} // namespace

void TabNavigation::create(lv_obj_t* parent, const int32_t w, TabHandler on_tab) {
    on_tab_ = std::move(on_tab);

    bar_ = lv_obj_create(parent);
    lv_obj_set_size(bar_, w, kTabH);
    lv_obj_set_pos(bar_, 0, 0);
    lv_obj_set_style_pad_all(bar_, 4, 0);
    lv_obj_set_style_radius(bar_, 0, 0);
    lv_obj_set_style_border_width(bar_, 0, 0);
    lv_obj_set_style_bg_color(bar_, lv_color_hex(0x1E2128), 0);
    lv_obj_set_style_bg_opa(bar_, LV_OPA_COVER, 0);
    lv_obj_clear_flag(bar_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(bar_, LV_SCROLLBAR_MODE_OFF);
    lv_obj_set_flex_flow(bar_, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(bar_, 6, 0);

    const int32_t tab_w = (w - 8 - 12) / 3;
    for (int i = 0; i < 3; ++i) {
        lv_obj_t* btn = lv_button_create(bar_);
        lv_obj_set_size(btn, tab_w, kTabH - 8);
        lv_obj_set_style_text_font(btn, &lv_font_panel_ui_20, 0);
        lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scrollbar_mode(btn, LV_SCROLLBAR_MODE_OFF);
        lv_obj_add_event_cb(btn, on_tab_event, LV_EVENT_CLICKED, this);
        lv_obj_set_user_data(btn, reinterpret_cast<void*>(static_cast<intptr_t>(i)));

        lv_obj_t* label = lv_label_create(btn);
        lv_label_set_text(label, kTabTitles[i]);
        lv_obj_center(label);

        tabs_[static_cast<size_t>(i)] = btn;
    }

    active_ = 0;
    for (int i = 0; i < 3; ++i) {
        style_tab_btn(tabs_[static_cast<size_t>(i)], i == 0);
    }
}

void TabNavigation::set_active(const int tab_index) {
    if (tab_index < 0 || tab_index > 2) {
        return;
    }
    active_ = tab_index;
    for (int i = 0; i < 3; ++i) {
        style_tab_btn(tabs_[static_cast<size_t>(i)], i == tab_index);
    }
}

void TabNavigation::on_tab_event(lv_event_t* e) {
    auto* self = static_cast<TabNavigation*>(lv_event_get_user_data(e));
    lv_obj_t* btn = static_cast<lv_obj_t*>(lv_event_get_target(e));
    const int idx = static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(btn)));
    if (idx == self->active_) {
        return;
    }
    self->set_active(idx);
    if (self->on_tab_) {
        self->on_tab_(idx);
    }
}

} // namespace ui