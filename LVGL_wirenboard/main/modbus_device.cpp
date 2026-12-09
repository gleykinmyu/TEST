#include "modbus_device.hpp"

#include "app_config.h"
#include "modbus_rules.h"
#include "wb_master_activity.h"

#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "mbcontroller.h"
#include "sdkconfig.h"

#include <atomic>
#include <mutex>

namespace {

static const char* TAG = "esp_mb_slave";

static panel::Registers g_regs;
static void* g_slave = nullptr;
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
static_assert(CONFIG_FMB_BUFFER_SIZE >= panel::kLabelWritePduLen + 3,
              "CONFIG_FMB_BUFFER_SIZE too small for FC16 label rewrite PDU");
#endif

mb_exception_t rule_to_exception(uint8_t code) {
    return static_cast<mb_exception_t>(code);
}

bool request_prologue(uint8_t& uid) {
    ESP_ERROR_CHECK(mbc_slave_get_request_uid(g_slave, &uid));
    if (uid == 0) {
        return false;
    }
    if (uid == app_config::kModbusSlaveId) {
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

void notify_ui(const uint32_t bits) {
    if (bits == 0) {
        return;
    }
    const TaskHandle_t ui = g_ui_task.load(std::memory_order_acquire);
    if (ui != nullptr) {
        xTaskNotify(ui, bits, eSetBits);
    }
}

extern "C" mb_exception_t panel_wrap_fc02(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = panel::check_read_discrete(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc02, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc03(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = panel::check_read_regs(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc03, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc04(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint8_t rule = panel::check_read_regs(frame_ptr, *len);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    return call_std(g_std_fc04, inst, frame_ptr, len);
}

extern "C" mb_exception_t panel_wrap_fc06(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint16_t reg = static_cast<uint16_t>((frame_ptr[1] << 8) | frame_ptr[2]);
    uint16_t original_value = 0;
    const uint8_t rule = panel::prepare_write_single(frame_ptr, *len, original_value);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    const mb_exception_t ex = call_std(g_std_fc06, inst, frame_ptr, len);
    if (ex == MB_EX_NONE) {
        if (reg >= panel::kHoldEnabledBase &&
            reg < panel::kHoldEnabledBase + panel::kButtonCount) {
            const size_t idx = reg - panel::kHoldEnabledBase;
            const uint16_t norm =
                static_cast<uint16_t>((frame_ptr[3] << 8) | frame_ptr[4]);
            if (norm == 0) {
                std::lock_guard lock(modbus_device::reg_mutex);
                panel::set_bit(g_regs.discrete, idx, false);
            }
        }
        panel::restore_write_single(frame_ptr, original_value);
        notify_ui(panel::holding_dirty_bits(reg, 1));
    }
    return ex;
}

extern "C" mb_exception_t panel_wrap_fc10(void* inst, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr) {
        ++g_exception_count;
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    uint8_t uid = 0;
    if (!request_prologue(uid)) {
        return MB_EX_NONE;
    }
    const uint16_t start = static_cast<uint16_t>((frame_ptr[1] << 8) | frame_ptr[2]);
    uint16_t original_qty = 0;
    const uint8_t rule = panel::prepare_write_label(frame_ptr, *len, original_qty);
    if (rule != 0) {
        ++g_exception_count;
        return rule_to_exception(rule);
    }
    const mb_exception_t ex = call_std(g_std_fc10, inst, frame_ptr, len);
    if (ex == MB_EX_NONE && original_qty != 0) {
        panel::restore_write_multi_qty(frame_ptr, original_qty);
        notify_ui(panel::holding_dirty_bits(start, panel::kLabelRegCount));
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
    // esp-modbus always allocates the register-event queue (size 0 fails xQueueCreate).
    // When full, each access blocks the Modbus task for MB_PAR_INFO_TOUT ticks — drain only.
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

namespace modbus_device {

void RegMutex::lock() {
    configASSERT(g_slave);
    ESP_ERROR_CHECK(mbc_slave_lock(g_slave));
}

void RegMutex::unlock() {
    mbc_slave_unlock(g_slave);
}

void set_ui_task(const TaskHandle_t task) {
    g_ui_task.store(task, std::memory_order_release);
}

panel::Registers& registers() {
    return g_regs;
}

void start() {
    panel::registers_init(g_regs, static_cast<uint32_t>(esp_random()));

    mb_communication_info_t comm_config{};
    comm_config.ser_opts.mode = MB_RTU;
    comm_config.ser_opts.port = app_config::kUartPort;
    comm_config.ser_opts.uid = app_config::kModbusSlaveId;
    comm_config.ser_opts.response_tout_ms = 0;
    comm_config.ser_opts.test_tout_us = 0;
    comm_config.ser_opts.baudrate = app_config::kUartBaud;
    comm_config.ser_opts.data_bits = app_config::kUartDataBits;
    comm_config.ser_opts.stop_bits = app_config::kUartStopBits;
    comm_config.ser_opts.parity = app_config::kUartParity;

    ESP_ERROR_CHECK(mbc_slave_create_serial(&comm_config, &g_slave));

    mb_register_area_descriptor_t reg_area{};
    reg_area.type = MB_PARAM_HOLDING;
    reg_area.start_offset = 0;
    reg_area.address = static_cast<void*>(&g_regs.holding);
    reg_area.size = sizeof(panel::HoldingRegs);
    reg_area.access = MB_ACCESS_RW;
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));

    reg_area.type = MB_PARAM_INPUT;
    reg_area.start_offset = 0;
    reg_area.address = static_cast<void*>(&g_regs.input);
    reg_area.size = sizeof(panel::InputRegs);
    reg_area.access = MB_ACCESS_RO;
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));

    reg_area.type = MB_PARAM_DISCRETE;
    reg_area.start_offset = 0;
    reg_area.address = static_cast<void*>(g_regs.discrete);
    reg_area.size = panel::kDiscreteBytes;
    reg_area.access = MB_ACCESS_RO;
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(g_slave, reg_area));

    install_fc_wrapper(0x02, panel_wrap_fc02, g_std_fc02);
    install_fc_wrapper(0x03, panel_wrap_fc03, g_std_fc03);
    install_fc_wrapper(0x04, panel_wrap_fc04, g_std_fc04);
    install_fc_wrapper(0x06, panel_wrap_fc06, g_std_fc06);
    install_fc_wrapper(0x10, panel_wrap_fc10, g_std_fc10);

    // FC23 read/write multiple holding bypasses modbus_rules; remove → exception 0x01.
    ESP_ERROR_CHECK(mbc_delete_handler(g_slave, 0x17));

    ESP_ERROR_CHECK(uart_set_pin(app_config::kUartPort, app_config::kUartTxGpio,
                                 app_config::kUartRxGpio, UART_PIN_NO_CHANGE,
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
             "esp-modbus slave uid=%u UART%d %lu 8N2 TX=%d RX=%d",
             app_config::kModbusSlaveId, static_cast<int>(app_config::kUartPort),
             static_cast<unsigned long>(app_config::kUartBaud), app_config::kUartTxGpio,
             app_config::kUartRxGpio);
}

} // namespace modbus_device