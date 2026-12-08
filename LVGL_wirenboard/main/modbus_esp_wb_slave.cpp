#include "modbus_esp_wb_slave.hpp"

#include "app_config.h"
#include "fast_modbus.h"
#include "latency_diag.hpp"
#include "modbus_map.h"
#include "modbus_register_server.h"
#include "modbus_rtu.h"
#include "wb_master_activity.h"

#include "driver/uart.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbcontroller.h"

#include <cstring>
#include <vector>

namespace {

static const char* TAG = "esp_mb_wb_slave";
static panel::ButtonModel* g_model = nullptr;
static panel::ModbusRegisterServer* g_server = nullptr;
static panel::FastModbusEngine* g_fast = nullptr;

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
static uint32_t g_response_count = 0;
static uint32_t g_exception_count = 0;
static uint32_t g_fc03_count = 0;
static esp_timer_handle_t g_diag_timer = nullptr;

void record_fc_process_us(const uint8_t func, const int64_t delta_us) {
    switch (func) {
    case 0x02:
        latency_diag::record_us(latency_diag::Metric::Fc02, delta_us);
        break;
    case 0x04:
        latency_diag::record_us(latency_diag::Metric::Fc04, delta_us);
        break;
    case 0x06:
        latency_diag::record_us(latency_diag::Metric::Fc06, delta_us);
        break;
    case 0x10:
        latency_diag::record_us(latency_diag::Metric::Fc16, delta_us);
        break;
    default:
        break;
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
             "heap int free=%u min=%u spiram free=%u min=%u rsp=%lu exc=%lu fc03=%lu (wire "
             "RX-end→TX-start not visible inside esp-modbus)",
             static_cast<unsigned>(heap_free), static_cast<unsigned>(heap_min),
             static_cast<unsigned>(spiram_free), static_cast<unsigned>(spiram_min),
             static_cast<unsigned long>(g_response_count),
             static_cast<unsigned long>(g_exception_count),
             static_cast<unsigned long>(g_fc03_count));
#if CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS
    static char stats_buf[2048];
    vTaskGetRunTimeStats(stats_buf);
    ESP_LOGI(TAG, "runtime stats:\n%s", stats_buf);
#endif
}
#endif // APP_LATENCY_DIAG

extern "C" mb_exception_t panel_mbs_fc_handler(void* /*inst*/, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_server == nullptr) {
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    const uint8_t addr = frame_ptr[-1];
    if (addr == 0) {
        return MB_EX_NONE;
    }

    const uint16_t req_pdu_len = *len;
    std::vector<uint8_t> rtu;
    rtu.reserve(static_cast<size_t>(req_pdu_len) + 3);
    rtu.push_back(addr);
    rtu.insert(rtu.end(), frame_ptr, frame_ptr + req_pdu_len);
    const uint16_t crc = panel::modbus_crc16(rtu.data(), rtu.size());
    rtu.push_back(static_cast<uint8_t>(crc & 0xFF));
    rtu.push_back(static_cast<uint8_t>(crc >> 8));

    const auto req = panel::modbus_parse_request(rtu.data(), rtu.size());
    if (!req.has_value()) {
        return MB_EX_ILLEGAL_DATA_VALUE;
    }

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t proc_start_us = esp_timer_get_time();
#endif

    if (addr == app_config::kModbusSlaveId) {
        panel::wb_master_activity_note(esp_timer_get_time());
    }

    std::vector<uint8_t> out;
    uint8_t ex_code = 0;
    const auto res = g_server->process(app_config::kModbusSlaveId, *req, out, ex_code);
    if (res == panel::ModbusProcessResult::NotForUs) {
        return MB_EX_NONE;
    }

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t proc_delta_us = esp_timer_get_time() - proc_start_us;
    if (req->function == 0x03) {
        g_fc03_count++;
    } else {
        record_fc_process_us(req->function, proc_delta_us);
    }
#endif

    if (res != panel::ModbusProcessResult::Handled && res != panel::ModbusProcessResult::Exception) {
        return MB_EX_NONE;
    }
    if (out.size() < 4) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        g_exception_count++;
#endif
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }

    const size_t pdu_len = out.size() - 3;
    if (pdu_len > 250) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        g_exception_count++;
#endif
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }

    std::memcpy(frame_ptr, out.data() + 1, pdu_len);
    *len = static_cast<uint16_t>(pdu_len);

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    if (res == panel::ModbusProcessResult::Exception) {
        g_exception_count++;
    } else {
        g_response_count++;
    }
#endif

    return MB_EX_NONE;
}

extern "C" mb_exception_t panel_mbs_fc46_handler(void* /*inst*/, uint8_t* frame_ptr, uint16_t* len) {
    if (frame_ptr == nullptr || len == nullptr || g_fast == nullptr) {
        return MB_EX_SLAVE_DEVICE_FAILURE;
    }
    const uint8_t addr = frame_ptr[-1];
    if (addr == 0) {
        return MB_EX_NONE;
    }

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t proc_start_us = esp_timer_get_time();
#endif
    panel::wb_master_activity_note(esp_timer_get_time());

    uint8_t out_pdu[250];
    const auto res = panel::fast_modbus_fc46_unicast(*g_fast, app_config::kModbusSlaveId, addr,
                                                     frame_ptr, *len, out_pdu, sizeof(out_pdu));
    if (!res.processed) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        g_exception_count++;
#endif
        switch (res.exception) {
        case panel::kFc46ExIllegalFunction:
            return MB_EX_ILLEGAL_FUNCTION;
        case panel::kFc46ExIllegalDataValue:
            return MB_EX_ILLEGAL_DATA_VALUE;
        default:
            return MB_EX_SLAVE_DEVICE_FAILURE;
        }
    }

    std::memcpy(frame_ptr, out_pdu, res.pdu_len);
    *len = static_cast<uint16_t>(res.pdu_len);

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    latency_diag::record_us(latency_diag::Metric::Fast46Config, esp_timer_get_time() - proc_start_us);
    g_response_count++;
#endif

    return MB_EX_NONE;
}

void register_fc_handler(void* mbc_slave_handle, uint8_t func) {
    esp_err_t err = mbc_set_handler(mbc_slave_handle, func, panel_mbs_fc_handler);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "mbc_set_handler FC%02X err=0x%x", func, static_cast<unsigned>(err));
        ESP_ERROR_CHECK(err);
    }
}

} // namespace

namespace modbus_esp_wb_slave {

void start(panel::ButtonModel& model) {
    static panel::ModbusRegisterServer server(model);
    static panel::FastModbusEngine fast(model, app_config::kFastModbusServerId);
    g_model = &model;
    g_server = &server;
    g_fast = &fast;

    void* mbc_slave_handle = nullptr;
    mb_communication_info_t comm_config{};
    comm_config.ser_opts.mode = MB_RTU;
    comm_config.ser_opts.port = app_config::kUartPort;
    comm_config.ser_opts.uid = app_config::kModbusSlaveId;
    comm_config.ser_opts.response_tout_ms = 0;
    comm_config.ser_opts.test_tout_us = 0;
    comm_config.ser_opts.baudrate = static_cast<int>(app_config::kUartBaud);
    comm_config.ser_opts.data_bits = app_config::kUartDataBits;
    comm_config.ser_opts.stop_bits = app_config::kUartStopBits;
    comm_config.ser_opts.parity = UART_PARITY_DISABLE;

    ESP_ERROR_CHECK(mbc_slave_create_serial(&comm_config, &mbc_slave_handle));

    register_fc_handler(mbc_slave_handle, 0x02);
    register_fc_handler(mbc_slave_handle, 0x03);
    register_fc_handler(mbc_slave_handle, 0x04);
    register_fc_handler(mbc_slave_handle, 0x06);
    register_fc_handler(mbc_slave_handle, 0x10);
    ESP_ERROR_CHECK(mbc_set_handler(mbc_slave_handle, panel::FastModbusEngine::kFuncVendor,
                                    panel_mbs_fc46_handler));

    ESP_ERROR_CHECK(uart_set_pin(app_config::kUartPort, app_config::kUartTxGpio, app_config::kUartRxGpio,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));

    ESP_ERROR_CHECK(mbc_slave_start(mbc_slave_handle));

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    if (g_diag_timer == nullptr) {
        const esp_timer_create_args_t targs = {
            .callback = diag_timer_cb,
            .arg = nullptr,
            .dispatch_method = ESP_TIMER_TASK,
            .name = "esp_mb_wb",
            .skip_unhandled_events = true,
        };
        ESP_ERROR_CHECK(esp_timer_create(&targs, &g_diag_timer));
        ESP_ERROR_CHECK(esp_timer_start_periodic(g_diag_timer, 5 * 1000 * 1000));
    }
#endif

    ESP_LOGI(TAG,
             "esp-modbus slave uid=%u UART%d %lu 8N2 TX=%d RX=%d FC 0x46 sub 0x18 via FastModbusEngine",
             app_config::kModbusSlaveId, static_cast<int>(app_config::kUartPort),
             static_cast<unsigned long>(app_config::kUartBaud), app_config::kUartTxGpio,
             app_config::kUartRxGpio);
}

void notify_button_press(const size_t index, const uint16_t counter) {
    if (g_fast == nullptr) {
        return;
    }
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t t0 = esp_timer_get_time();
#endif
    g_fast->notify_press_counter_event(index, counter);
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    latency_diag::record_us(latency_diag::Metric::FastNotify, esp_timer_get_time() - t0);
    const size_t depth =
        g_fast->queue_depth() + (g_fast->in_flight_active() ? static_cast<size_t>(1) : 0);
    latency_diag::note_fast_queue_depth(depth);
#endif
}

void notify_discrete_input(const size_t index) {
    if (g_fast == nullptr || g_model == nullptr || index >= panel::kButtonCount) {
        return;
    }
    const auto s = g_model->snapshot(index);
    g_fast->notify_discrete_input_event(index, s.pressed && s.enabled);
}

} // namespace modbus_esp_wb_slave