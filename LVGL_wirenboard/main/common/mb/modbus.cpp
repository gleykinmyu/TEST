#include "mb/modbus.hpp"

#include "mb/esp_mb_glue.h"
#include "mb/esp_pdu_check.h"
#include "mb/wb_master_activity.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "mbcontroller.h"

#include <type_traits>

namespace {

const char* TAG = "esp_mb_slave";

panel::Modbus* g_modbus = nullptr;
mb_fn_handler_fp g_std_fc15{};
mb_fn_handler_fp g_std_fc16{};

void write_hook_thunk(void* ctx) {
    static_cast<panel::Modbus*>(ctx)->notify_ui();
}

using mbc_reg_holding_slave_cb_t =
    mb_err_enum_t(mb_base_t*, uint8_t*, uint16_t, uint16_t, mb_reg_mode_enum_t);
using mbc_reg_input_slave_cb_t = mb_err_enum_t(mb_base_t*, uint8_t*, uint16_t, uint16_t);
using mbc_reg_discrete_slave_cb_t = mb_err_enum_t(mb_base_t*, uint8_t*, uint16_t, uint16_t);
using mbc_reg_coils_slave_cb_t =
    mb_err_enum_t(mb_base_t*, uint8_t*, uint16_t, uint16_t, mb_reg_mode_enum_t);

static_assert(std::is_same_v<decltype(mbc_reg_holding_slave_cb), mbc_reg_holding_slave_cb_t>);
static_assert(std::is_same_v<decltype(mbc_reg_input_slave_cb), mbc_reg_input_slave_cb_t>);
static_assert(std::is_same_v<decltype(mbc_reg_discrete_slave_cb), mbc_reg_discrete_slave_cb_t>);
static_assert(std::is_same_v<decltype(mbc_reg_coils_slave_cb), mbc_reg_coils_slave_cb_t>);

extern "C" mb_exception_t panel_wrap_fc15(void* inst, uint8_t* pdu, uint16_t* len) {
    if (panel::esp_check_fc15_pdu(pdu, *len) != 0) {
        panel::esp_mb_note_result(false);
        return MB_EX_ILLEGAL_DATA_VALUE;
    }
    return g_std_fc15(inst, pdu, len);
}

extern "C" mb_exception_t panel_wrap_fc16(void* inst, uint8_t* pdu, uint16_t* len) {
    if (panel::esp_check_fc16_pdu(pdu, *len) != 0) {
        panel::esp_mb_note_result(false);
        return MB_EX_ILLEGAL_DATA_VALUE;
    }
    return g_std_fc16(inst, pdu, len);
}

} // namespace

namespace panel {

Modbus& Modbus::instance() {
    configASSERT(g_modbus != nullptr);
    return *g_modbus;
}

Modbus::Modbus(const Config& cfg) : config_(cfg) {
    configASSERT(g_modbus == nullptr);
    g_modbus = this;

    access_.set_write_hook(write_hook_thunk, this);
    esp_mb_bind(&access_);

    mb_communication_info_t comm_config{};
    comm_config.ser_opts.mode = MB_RTU;
    comm_config.ser_opts.port = cfg.port;
    comm_config.ser_opts.uid = cfg.slave_id;
    comm_config.ser_opts.response_tout_ms = 0;
    comm_config.ser_opts.test_tout_us = 0;
    comm_config.ser_opts.baudrate = cfg.baud;
    comm_config.ser_opts.data_bits = cfg.data_bits;
    comm_config.ser_opts.stop_bits = cfg.stop_bits;
    comm_config.ser_opts.parity = cfg.parity;

    ESP_ERROR_CHECK(mbc_slave_create_serial(&comm_config, &slave_));
}

bool esp_mb_begin_request() {
    Modbus& mb = Modbus::instance();
    uint8_t uid = 0;
    ESP_ERROR_CHECK(mbc_slave_get_request_uid(mb.slave_, &uid));
    if (uid == 0) {
        return false;
    }
    if (uid == mb.config_.slave_id) {
        wb_master_activity_note(esp_timer_get_time());
    }
    return true;
}

void esp_mb_note_result(const bool ok) {
    Modbus& mb = Modbus::instance();
    if (ok) {
        mb.reg_ok_count_.fetch_add(1, std::memory_order_relaxed);
    } else {
        mb.reg_err_count_.fetch_add(1, std::memory_order_relaxed);
    }
}

void Modbus::diag_timer_cb(void*) {
    panel::Modbus& mb = Modbus::instance();
    const size_t heap_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const size_t heap_min = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    size_t spiram_free = 0;
    size_t spiram_min = 0;
#if CONFIG_SPIRAM
    spiram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    spiram_min = heap_caps_get_minimum_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
    ESP_LOGI(TAG,
             "heap int free=%u min=%u spiram free=%u min=%u reg_ok=%lu reg_err=%lu",
             static_cast<unsigned>(heap_free), static_cast<unsigned>(heap_min),
             static_cast<unsigned>(spiram_free), static_cast<unsigned>(spiram_min),
             static_cast<unsigned long>(mb.reg_ok_count_.load(std::memory_order_relaxed)),
             static_cast<unsigned long>(mb.reg_err_count_.load(std::memory_order_relaxed)));
}

void Modbus::notify_ui() {
    const TaskHandle_t ui = ui_task_.load(std::memory_order_acquire);
    if (ui != nullptr) {
        xTaskNotify(ui, 1, eSetBits);
    }
}

void Modbus::set_ui_task(const TaskHandle_t task) {
    ui_task_.store(task, std::memory_order_release);
}

bool Modbus::add_areas(const AreaSpec* specs, size_t n) {
    if (specs == nullptr) {
        add_failed_ = true;
        return false;
    }
    if (!access_.add_areas(specs, n)) {
        ESP_LOGE(TAG, "add_areas failed (n=%u)", static_cast<unsigned>(n));
        add_failed_ = true;
        return false;
    }
    return true;
}

esp_err_t Modbus::start() {
    if (started_ || add_failed_ || access_.size() == 0) {
        return ESP_ERR_INVALID_STATE;
    }
    started_ = true;

    access_.freeze();

    ESP_ERROR_CHECK(mbc_get_handler(slave_, 0x0F, &g_std_fc15));
    if (g_std_fc15 != nullptr) {
        ESP_ERROR_CHECK(mbc_set_handler(slave_, 0x0F, panel_wrap_fc15));
    } else {
        ESP_LOGW(TAG, "FC15 handler not installed (disabled in stack config?)");
    }

    ESP_ERROR_CHECK(mbc_get_handler(slave_, 0x10, &g_std_fc16));
    if (g_std_fc16 != nullptr) {
        ESP_ERROR_CHECK(mbc_set_handler(slave_, 0x10, panel_wrap_fc16));
    } else {
        ESP_LOGW(TAG, "FC16 handler not installed (disabled in stack config?)");
    }

    mb_fn_handler_fp fc23 = nullptr;
    if (mbc_get_handler(slave_, 0x17, &fc23) == ESP_OK && fc23 != nullptr) {
        (void)mbc_delete_handler(slave_, 0x17);
    }

    ESP_ERROR_CHECK(uart_set_pin(config_.port, config_.tx_gpio, config_.rx_gpio,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(mbc_slave_start(slave_));

    if (diag_timer_ == nullptr) {
        const esp_timer_create_args_t targs = {
            .callback = diag_timer_cb,
            .arg = nullptr,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "esp_mb",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&targs, &diag_timer_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(diag_timer_, 5 * 1000 * 1000));
    }

    ESP_LOGI(TAG,
             "esp-modbus slave uid=%u UART%d %lu data_bits=%d parity=%d stop_bits=%d TX=%d RX=%d",
             config_.slave_id, static_cast<int>(config_.port),
             static_cast<unsigned long>(config_.baud), static_cast<int>(config_.data_bits),
             static_cast<int>(config_.parity), static_cast<int>(config_.stop_bits),
             config_.tx_gpio, config_.rx_gpio);
    return ESP_OK;
}

} // namespace panel