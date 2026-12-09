#include "mb/modbus.hpp"

#include "mb/reg_lock.h"
#include "mb/wb_master_activity.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "mbcontroller.h"

namespace {

const char* TAG = "esp_mb_slave";

panel::Modbus* g_modbus = nullptr;
mb_fn_handler_fp g_std_fc[5]{};

uint16_t pdu_read_u16_be(const uint8_t* p) {
    return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

} // namespace

namespace panel {

struct StdFcGate {
    static mb_exception_t invoke(size_t index, void* inst, uint8_t* pdu, uint16_t* len) {
        return static_cast<mb_exception_t>(
            Modbus::instance().wrap_handler(index, inst, pdu, len));
    }
};

extern "C" mb_exception_t panel_wrap_fc02(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    return StdFcGate::invoke(0, inst, frame_ptr, len);
}
extern "C" mb_exception_t panel_wrap_fc03(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    return StdFcGate::invoke(1, inst, frame_ptr, len);
}
extern "C" mb_exception_t panel_wrap_fc04(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    return StdFcGate::invoke(2, inst, frame_ptr, len);
}
extern "C" mb_exception_t panel_wrap_fc06(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    return StdFcGate::invoke(3, inst, frame_ptr, len);
}
extern "C" mb_exception_t panel_wrap_fc10(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    return StdFcGate::invoke(4, inst, frame_ptr, len);
}

} // namespace panel

namespace panel {

Modbus& Modbus::instance() {
    configASSERT(g_modbus != nullptr);
    return *g_modbus;
}

Modbus::Modbus(const Config& cfg) : config_(cfg) {
    configASSERT(g_modbus == nullptr);
    g_modbus = this;

    add_failed_ = false;
    any_areas_ = false;
    areas_.clear();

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

bool Modbus::request_prologue(uint8_t& uid) {
    ESP_ERROR_CHECK(mbc_slave_get_request_uid(slave_, &uid));
    if (uid == 0) {
        return false;
    }
    if (uid == config_.slave_id) {
        wb_master_activity_note(esp_timer_get_time());
    }
    return true;
}

void Modbus::note_handler_result(const int ex) {
    if (ex == MB_EX_NONE) {
        response_count_.fetch_add(1, std::memory_order_relaxed);
    } else {
        exception_count_.fetch_add(1, std::memory_order_relaxed);
    }
}

int Modbus::wrap_handler(const size_t std_fc_index, void* inst, uint8_t* pdu, uint16_t* len) {
    if (pdu == nullptr || len == nullptr) {
        exception_count_.fetch_add(1, std::memory_order_relaxed);
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    const mb_fn_handler_fp std_mb = g_std_fc[std_fc_index];
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t fc = pdu[0];
    if (*len < 5) {
        const mb_exception_t ex = std_mb(inst, pdu, len);
        note_handler_result(ex);
        return ex;
    }
    const uint16_t addr = pdu_read_u16_be(pdu + 1);
    const uint16_t qty = (fc == 0x06) ? uint16_t{1} : pdu_read_u16_be(pdu + 3);
    uint8_t rule = 0;
    if (fc == 0x02) {
        rule = areas_.check_discrete_read(addr, qty);
    } else if (fc == 0x10) {
        rule = check_fc16_frame(pdu, *len);
    }
    if (rule != 0) {
        exception_count_.fetch_add(1, std::memory_order_relaxed);
        return static_cast<mb_exception_t>(rule);
    }
    const mb_exception_t ex = std_mb(inst, pdu, len);
    note_handler_result(ex);
    if (ex == MB_EX_NONE && (fc == 0x06 || fc == 0x10)) {
        (void)areas_.route_holding_write(addr, qty);
        notify_ui();
    }
    return ex;
}

void Modbus::install_fc_wrapper(const uint8_t fc, const size_t index) {
    static const mb_fn_handler_fp kWrap[5] = {
        panel_wrap_fc02, panel_wrap_fc03, panel_wrap_fc04, panel_wrap_fc06, panel_wrap_fc10,
    };
    ESP_ERROR_CHECK(mbc_get_handler(slave_, fc, &g_std_fc[index]));
    if (g_std_fc[index] == nullptr) {
        ESP_ERROR_CHECK(ESP_ERR_INVALID_STATE);
    }
    ESP_ERROR_CHECK(mbc_set_handler(slave_, fc, kWrap[index]));
}

void Modbus::poll_slave_events() {
    mb_param_info_t info{};
    for (;;) {
        const esp_err_t first = mbc_slave_get_param_info(slave_, &info, 1000);
        if (first != ESP_OK) {
            if (first != ESP_ERR_TIMEOUT) {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            continue;
        }
        for (;;) {
            const esp_err_t drain = mbc_slave_get_param_info(slave_, &info, 0);
            if (drain != ESP_OK) {
                break;
            }
        }
    }
}

void Modbus::mb_event_task(void*) {
    Modbus::instance().poll_slave_events();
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
             "heap int free=%u min=%u spiram free=%u min=%u rsp=%lu exc=%lu",
             static_cast<unsigned>(heap_free), static_cast<unsigned>(heap_min),
             static_cast<unsigned>(spiram_free), static_cast<unsigned>(spiram_min),
             static_cast<unsigned long>(
                 mb.response_count_.load(std::memory_order_relaxed)),
             static_cast<unsigned long>(
                 mb.exception_count_.load(std::memory_order_relaxed)));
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

void Modbus::lock() {
    configASSERT(slave_);
    ESP_ERROR_CHECK(mbc_slave_lock(slave_));
}

void Modbus::unlock() {
    mbc_slave_unlock(slave_);
}

bool Modbus::add_areas(const AreaSpec* specs, size_t n) {
    if (specs == nullptr) {
        add_failed_ = true;
        return false;
    }
    if (!areas_.validate(specs, n)) {
        ESP_LOGE(TAG, "add_areas: validation failed (n=%u)", static_cast<unsigned>(n));
        add_failed_ = true;
        return false;
    }
    for (size_t i = 0; i < n; ++i) {
        const AreaSpec& s = specs[i];
        mb_register_area_descriptor_t reg_area{};
        reg_area.start_offset = s.start;
        reg_area.address = s.mem;
        switch (s.type) {
        case AreaType::Holding:
            reg_area.type = MB_PARAM_HOLDING;
            reg_area.size = static_cast<size_t>(s.count) * 2;
            reg_area.access = MB_ACCESS_RW;
            break;
        case AreaType::Input:
            reg_area.type = MB_PARAM_INPUT;
            reg_area.size = static_cast<size_t>(s.count) * 2;
            reg_area.access = MB_ACCESS_RO;
            break;
        case AreaType::Discrete:
            reg_area.type = MB_PARAM_DISCRETE;
            reg_area.size = discrete_registered_bytes(s.count);
            reg_area.access = MB_ACCESS_RO;
            break;
        default:
            add_failed_ = true;
            return false;
        }
        const esp_err_t err = mbc_slave_set_descriptor(slave_, reg_area);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "mbc_slave_set_descriptor failed (i=%u err=%s)",
                     static_cast<unsigned>(i), esp_err_to_name(err));
            add_failed_ = true;
            return false;
        }
    }
    areas_.add(specs, n);
    any_areas_ = true;
    return true;
}

esp_err_t Modbus::start() {
    if (started_ || add_failed_ || !any_areas_) {
        return ESP_ERR_INVALID_STATE;
    }
    started_ = true;

    install_fc_wrapper(0x02, 0);
    install_fc_wrapper(0x03, 1);
    install_fc_wrapper(0x04, 2);
    install_fc_wrapper(0x06, 3);
    install_fc_wrapper(0x10, 4);

    ESP_ERROR_CHECK(mbc_delete_handler(slave_, 0x17));

    ESP_ERROR_CHECK(uart_set_pin(config_.port, config_.tx_gpio, config_.rx_gpio,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(mbc_slave_start(slave_));

    if (xTaskCreatePinnedToCore(mb_event_task, "mb_events", 3072, nullptr, 5, nullptr, 0) !=
        pdPASS) {
        ESP_LOGE(TAG, "xTaskCreatePinnedToCore(mb_events) failed");
        abort();
    }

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

void reg_lock() {
    Modbus::instance().lock();
}

void reg_unlock() {
    Modbus::instance().unlock();
}

} // namespace panel