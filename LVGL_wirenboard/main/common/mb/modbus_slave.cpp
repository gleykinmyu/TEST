#include "mb/modbus_slave.hpp"

#include "mb/reg_format.h"
#include "mb/reg_lock.h"
#include "mb/wb_master_activity.h"

#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "mbcontroller.h"
#include "sdkconfig.h"

#include <atomic>

namespace {

static const char* TAG = "esp_mb_slave";

static const panel::RegisterMap* g_map = nullptr;
static void* g_slave = nullptr;
static uint8_t g_slave_id = 0;
static std::atomic<TaskHandle_t> g_ui_task{nullptr};

static uint32_t g_response_count = 0;
static uint32_t g_exception_count = 0;
static esp_timer_handle_t g_diag_timer = nullptr;

static mb_fn_handler_fp g_std_fc02 = nullptr;
static mb_fn_handler_fp g_std_fc03 = nullptr;
static mb_fn_handler_fp g_std_fc04 = nullptr;
static mb_fn_handler_fp g_std_fc06 = nullptr;
static mb_fn_handler_fp g_std_fc10 = nullptr;

#if defined(CONFIG_FMB_BUFFER_SIZE)
static_assert(CONFIG_FMB_BUFFER_SIZE >= panel::kTextWritePduLen + 3,
              "CONFIG_FMB_BUFFER_SIZE too small for FC16 text rewrite PDU");
#endif

mb_exception_t rule_to_exception(uint8_t code) {
    return static_cast<mb_exception_t>(code);
}

bool request_prologue(uint8_t& uid) {
    ESP_ERROR_CHECK(mbc_slave_get_request_uid(g_slave, &uid));
    if (uid == 0) {
        return false;
    }
    if (uid == g_slave_id) {
        panel::wb_master_activity_note(esp_timer_get_time());
    }
    return true;
}

void note_handler_result(mb_exception_t ex) {
    if (ex == MB_EX_NONE) {
        ++g_response_count;
    } else {
        ++g_exception_count;
    }
}

mb_exception_t call_std(mb_fn_handler_fp std_fn, void* inst, uint8_t* frame_ptr, uint16_t* len) {
    const mb_exception_t ex = std_fn(inst, frame_ptr, len);
    note_handler_result(ex);
    return ex;
}

} // namespace

namespace modbus_slave {

void notify_ui() {
    const TaskHandle_t ui = g_ui_task.load(std::memory_order_acquire);
    if (ui != nullptr) {
        xTaskNotify(ui, 1, eSetBits);
    }
}

void set_ui_task(const TaskHandle_t task) {
    g_ui_task.store(task, std::memory_order_release);
}

} // namespace modbus_slave

namespace panel {

void reg_lock() {
    configASSERT(g_slave);
    ESP_ERROR_CHECK(mbc_slave_lock(g_slave));
}

void reg_unlock() {
    mbc_slave_unlock(g_slave);
}

} // namespace panel

namespace {

extern "C" mb_exception_t panel_wrap_fc02(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_map == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = g_map->check_read_discrete(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc02, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc03(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_map == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = g_map->check_read_holding(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc03, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc04(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_map == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = g_map->check_read_input(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc04, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc06(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_map == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    panel::WriteCtx ctx{};
    const uint8_t rule = g_map->prepare_write_single(frame_ptr, *len, ctx);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    const mb_exception_t ex = call_std(g_std_fc06, inst, frame_ptr, len);
    if (ex == MB_EX_NONE) {
        g_map->restore_response(frame_ptr, ctx);
        g_map->commit_write(ctx);
        modbus_slave::notify_ui();
    }
    return ex;
}

extern "C" mb_exception_t panel_wrap_fc10(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_map == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    panel::WriteCtx ctx{};
    const uint8_t rule = g_map->prepare_write_multiple(frame_ptr, *len, ctx);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    const mb_exception_t ex = call_std(g_std_fc10, inst, frame_ptr, len);
    if (ex == MB_EX_NONE && ctx.active) {
        g_map->restore_response(frame_ptr, ctx);
        g_map->commit_write(ctx);
        modbus_slave::notify_ui();
    }
    return ex;
}

void install_fc_wrapper(uint8_t fc, mb_fn_handler_fp wrapper, mb_fn_handler_fp& saved) {
    ESP_ERROR_CHECK(mbc_get_handler(g_slave, fc, &saved));
    if (saved == nullptr) {
        ESP_ERROR_CHECK(ESP_ERR_INVALID_STATE);
    }
    ESP_ERROR_CHECK(mbc_set_handler(g_slave, fc, wrapper));
}

void mb_event_task(void*) {
    mb_param_info_t info{};
    for (;;) {
        const esp_err_t first = mbc_slave_get_param_info(g_slave, &info, 1000);
        if (first != ESP_OK) {
            if (first != ESP_ERR_TIMEOUT) {
                vTaskDelay(pdMS_TO_TICKS(100));
            }
            continue;
        }
        for (;;) {
            const esp_err_t drain = mbc_slave_get_param_info(g_slave, &info, 0);
            if (drain != ESP_OK) {
                break;
            }
        }
    }
}

void diag_timer_cb(void*) {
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
             static_cast<unsigned long>(g_response_count),
             static_cast<unsigned long>(g_exception_count));
}

} // namespace

namespace modbus_slave {

void start(const SlaveConfig& config, const panel::RegisterMap& map) {
    g_map = &map;
    g_slave_id = config.slave_id;

    mb_communication_info_t comm_config{};
    comm_config.ser_opts.mode = MB_RTU;
    comm_config.ser_opts.port = config.port;
    comm_config.ser_opts.uid = config.slave_id;
    comm_config.ser_opts.response_tout_ms = 0;
    comm_config.ser_opts.test_tout_us = 0;
    comm_config.ser_opts.baudrate = config.baud;
    comm_config.ser_opts.data_bits = config.data_bits;
    comm_config.ser_opts.stop_bits = config.stop_bits;
    comm_config.ser_opts.parity = config.parity;

    ESP_ERROR_CHECK(mbc_slave_create_serial(&comm_config, &g_slave));

    size_t n_hold = 0;
    size_t n_in = 0;
    size_t n_disc = 0;

    mb_register_area_descriptor_t reg_area{};

    for (size_t i = 0; i < map.holding_count(); ++i) {
        const panel::HoldingRegion* hr = map.holding_at(i);
        reg_area.type = MB_PARAM_HOLDING;
        reg_area.start_offset = hr->start;
        reg_area.address = static_cast<void*>(hr->mem);
        reg_area.size = static_cast<size_t>(hr->count) * 2;
        reg_area.access = MB_ACCESS_RW;
        ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));
        ++n_hold;
    }

    for (size_t i = 0; i < map.input_count(); ++i) {
        const panel::InputRegion* ir = map.input_at(i);
        reg_area.type = MB_PARAM_INPUT;
        reg_area.start_offset = ir->start;
        reg_area.address = static_cast<void*>(ir->mem);
        reg_area.size = static_cast<size_t>(ir->count) * 2;
        reg_area.access = MB_ACCESS_RO;
        ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));
        ++n_in;
    }

    for (size_t i = 0; i < map.discrete_count(); ++i) {
        const panel::DiscreteRegion* dr = map.discrete_at(i);
        reg_area.type = MB_PARAM_DISCRETE;
        reg_area.start_offset = dr->start;
        reg_area.address = static_cast<void*>(dr->mem);
        reg_area.size = panel::discrete_registered_bytes(dr->bits);
        reg_area.access = MB_ACCESS_RO;
        ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));
        ++n_disc;
    }

    ESP_LOGI(TAG, "register descriptors holding=%u input=%u discrete=%u",
             static_cast<unsigned>(n_hold), static_cast<unsigned>(n_in),
             static_cast<unsigned>(n_disc));

    install_fc_wrapper(0x02, panel_wrap_fc02, g_std_fc02);
    install_fc_wrapper(0x03, panel_wrap_fc03, g_std_fc03);
    install_fc_wrapper(0x04, panel_wrap_fc04, g_std_fc04);
    install_fc_wrapper(0x06, panel_wrap_fc06, g_std_fc06);
    install_fc_wrapper(0x10, panel_wrap_fc10, g_std_fc10);

    ESP_ERROR_CHECK(mbc_delete_handler(g_slave, 0x17));

    ESP_ERROR_CHECK(uart_set_pin(config.port, config.tx_gpio, config.rx_gpio, UART_PIN_NO_CHANGE,
                                 UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(mbc_slave_start(g_slave));

    if (xTaskCreatePinnedToCore(mb_event_task, "mb_events", 3072, nullptr, 5, nullptr, 0) !=
        pdPASS) {
        ESP_LOGE(TAG, "xTaskCreatePinnedToCore(mb_events) failed");
        abort();
    }

    if (g_diag_timer == nullptr) {
        const esp_timer_create_args_t targs = {
            .callback = diag_timer_cb,
            .arg = nullptr,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "esp_mb",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&targs, &g_diag_timer));
        ESP_ERROR_CHECK(esp_timer_start_periodic(g_diag_timer, 5 * 1000 * 1000));
    }

    ESP_LOGI(TAG,
             "esp-modbus slave uid=%u UART%d %lu data_bits=%d parity=%d stop_bits=%d TX=%d RX=%d",
             config.slave_id, static_cast<int>(config.port),
             static_cast<unsigned long>(config.baud), static_cast<int>(config.data_bits),
             static_cast<int>(config.parity), static_cast<int>(config.stop_bits), config.tx_gpio,
             config.rx_gpio);
}

} // namespace modbus_slave