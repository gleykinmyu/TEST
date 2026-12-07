#include "modbus_uart_task.hpp"

#include "app_config.h"
#include "board_driver.hpp"
#include "fast_modbus.h"
#include "latency_diag.hpp"
#include "modbus_map.h"
#include "modbus_register_server.h"
#include "modbus_hooks.h"
#include "modbus_rtu.h"
#include "rs485_diag.hpp"
#include "ui_trace.hpp"
#include "wb_master_activity.h"

#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
#include "driver/uart.h"

#include <algorithm>
#endif

#if APP_RS485_DIAG_ENABLED
#endif

#include <algorithm>
#include <vector>

namespace {

panel::ButtonModel* g_model = nullptr;
panel::ModbusRegisterServer* g_server = nullptr;
panel::FastModbusEngine* g_fast = nullptr;

void notify_discrete_for_button(const size_t index) {
    if (g_fast == nullptr || g_model == nullptr || index >= panel::kButtonCount) {
        return;
    }
    const auto s = g_model->snapshot(index);
    g_fast->notify_discrete_input_event(index, s.pressed && s.enabled);
}

void on_enabled_changed(const size_t index) {
    notify_discrete_for_button(index);
}

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
void note_fast_engine_after_poll() {
    if (g_fast == nullptr) {
        return;
    }
    const size_t depth =
        g_fast->queue_depth() + (g_fast->in_flight_active() ? static_cast<size_t>(1) : 0);
    latency_diag::note_fast_queue_depth(depth);
    latency_diag::note_fast_retries(g_fast->retry_count());
}
#endif

constexpr uint16_t kFlagCrcOk = 1u << 0;
constexpr uint16_t kFlagException = 1u << 1;
constexpr uint16_t kFlagTxAttempted = 1u << 2;
constexpr uint16_t kFlagTxOk = 1u << 3;

size_t expected_frame_len(const std::vector<uint8_t>& buf) {
    if (buf.size() < 2) {
        return 0;
    }
    const uint8_t func = buf[1];
    if (func == 0x02 || func == 0x03 || func == 0x04 || func == 0x06) {
        return 8;
    }
    if (func == 0x10) {
        if (buf.size() < 7) {
            return 0;
        }
        return static_cast<size_t>(9 + buf[6]);
    }
    if (func == panel::FastModbusEngine::kFuncVendor) {
        return 0;
    }
    return 0;
}

size_t complete_frame_len(const std::vector<uint8_t>& buf) {
    if (buf.size() < 4) {
        return 0;
    }
    const size_t fixed = expected_frame_len(buf);
    if (fixed != 0) {
        return fixed;
    }
    if (buf[1] == panel::FastModbusEngine::kFuncVendor && buf.size() >= 5) {
        const size_t max_try = std::min(buf.size(), static_cast<size_t>(256));
        for (size_t len = 5; len <= max_try; ++len) {
            if (panel::modbus_verify_crc(buf.data(), len)) {
                return len;
            }
        }
    }
    return 0;
}

#if APP_RS485_DIAG_ENABLED
uint32_t diag_tick_ms() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

int64_t diag_now_us() {
    return esp_timer_get_time();
}

void parse_regs_from_frame(const uint8_t* frame, size_t len, uint16_t& start, uint16_t& qty) {
    start = 0;
    qty = 0;
    if (len < 6) {
        return;
    }
    start = static_cast<uint16_t>((frame[2] << 8) | frame[3]);
    qty = static_cast<uint16_t>((frame[4] << 8) | frame[5]);
}
#endif

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
void record_fc_timing(const uint8_t func, const int64_t delta_us) {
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

void record_fast_sub_timing(const uint8_t sub, const int64_t delta_us) {
    if (sub == panel::FastModbusEngine::kSubPoll) {
        latency_diag::record_us(latency_diag::Metric::Fast46Poll, delta_us);
    } else if (sub == panel::FastModbusEngine::kSubEventConfig) {
        latency_diag::record_us(latency_diag::Metric::Fast46Config, delta_us);
    }
}
#endif

bool process_frame_core(const uint8_t* frame, size_t frame_len, int* tx_bytes) {
    if (tx_bytes != nullptr) {
        *tx_bytes = 0;
    }
    if (frame_len < 4) {
        return false;
    }

#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t proc_start_us = esp_timer_get_time();
#endif

    if (frame[1] == panel::FastModbusEngine::kFuncVendor &&
        (frame[0] == panel::kFastModbusBroadcastAddr || frame[0] == app_config::kModbusSlaveId)) {
        const uint8_t sub = frame_len >= 3 ? frame[2] : 0;
        if (g_fast != nullptr) {
            if (auto rsp = g_fast->handle_frame(frame[0], frame, frame_len)) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
                record_fast_sub_timing(sub, esp_timer_get_time() - proc_start_us);
                if (sub == panel::FastModbusEngine::kSubPoll) {
                    note_fast_engine_after_poll();
                }
                const int64_t tx_start_us = esp_timer_get_time();
#endif
                const int n = board::uart_write(rsp->data(), static_cast<int>(rsp->size()));
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
                latency_diag::record_us(latency_diag::Metric::TxWrite, esp_timer_get_time() - tx_start_us);
#endif
                if (tx_bytes != nullptr) {
                    *tx_bytes = n;
                }
                return n > 0;
            }
        }
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        record_fast_sub_timing(sub, esp_timer_get_time() - proc_start_us);
#endif
        if (frame[0] == panel::kFastModbusBroadcastAddr) {
            return false;
        }
    }
    const auto req = panel::modbus_parse_request(frame, frame_len);
    if (!req.has_value() || g_server == nullptr) {
        return false;
    }
    if (req->slave != app_config::kModbusSlaveId) {
        return false;
    }
    panel::wb_master_activity_note(esp_timer_get_time());
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    const auto res = g_server->process(app_config::kModbusSlaveId, *req, out, ex);
    if (res == panel::ModbusProcessResult::Handled && !out.empty()) {
#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
        ui_trace::note_modbus_slave_frame();
        if (req->function == 0x06 && req->start_reg >= panel::kHoldColorBase &&
            req->start_reg < panel::kHoldColorBase + panel::kButtonCount) {
            const size_t btn = req->start_reg - panel::kHoldColorBase;
            ui_trace::note_modbus_fc06_color(static_cast<uint8_t>(btn), req->write_single_value);
        }
#endif
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        record_fc_timing(req->function, esp_timer_get_time() - proc_start_us);
        const int64_t tx_start_us = esp_timer_get_time();
#endif
        const int n = board::uart_write(out.data(), static_cast<int>(out.size()));
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::record_us(latency_diag::Metric::TxWrite, esp_timer_get_time() - tx_start_us);
#endif
        if (tx_bytes != nullptr) {
            *tx_bytes = n;
        }
        return n > 0;
    }
    if (res == panel::ModbusProcessResult::Exception && !out.empty()) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        record_fc_timing(req->function, esp_timer_get_time() - proc_start_us);
        const int64_t tx_start_us = esp_timer_get_time();
#endif
        const int n = board::uart_write(out.data(), static_cast<int>(out.size()));
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::record_us(latency_diag::Metric::TxWrite, esp_timer_get_time() - tx_start_us);
#endif
        if (tx_bytes != nullptr) {
            *tx_bytes = n;
        }
        return n > 0;
    }
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    record_fc_timing(req->function, esp_timer_get_time() - proc_start_us);
#endif
    return false;
}

#if APP_RS485_DIAG_ENABLED
void handle_complete_frame(const uint8_t* frame, size_t frame_len, int64_t rx_end_us) {
    const uint32_t rx_tick = static_cast<uint32_t>(rx_end_us / 1000);
    const uint8_t slave = frame[0];
    const uint8_t func = frame_len >= 2 ? frame[1] : 0;

    if (!panel::modbus_verify_crc(frame, frame_len)) {
        rs485_diag::inc_crc_fail();
        rs485_diag::push_discard(rs485_diag::DiscardReason::CrcFail, rx_tick, slave, func,
                                 static_cast<uint16_t>(frame_len));
        return;
    }

    uint16_t start_reg = 0;
    uint16_t qty = 0;
    parse_regs_from_frame(frame, frame_len, start_reg, qty);

    if (slave == panel::kFastModbusBroadcastAddr && func == panel::FastModbusEngine::kFuncVendor) {
        int tx_bytes = 0;
        const int64_t tx_start = diag_now_us();
        const bool tx_ok = process_frame_core(frame, frame_len, &tx_bytes);
        const uint32_t rx_to_tx =
            tx_ok ? static_cast<uint32_t>(tx_start - rx_end_us) : 0;
        uint16_t flags = kFlagCrcOk;
        if (tx_bytes > 0) {
            flags |= kFlagTxAttempted;
            if (tx_ok) {
                flags |= kFlagTxOk;
            }
        }
        rs485_diag::push_frame(rx_tick, slave, func, start_reg, qty, static_cast<uint16_t>(frame_len),
                               flags, 0, rx_to_tx);
        return;
    }

    const auto req = panel::modbus_parse_request(frame, frame_len);
    if (!req.has_value()) {
        rs485_diag::push_discard(rs485_diag::DiscardReason::ParseFail, rx_tick, slave, func,
                                 static_cast<uint16_t>(frame_len));
        return;
    }
    start_reg = req->start_reg;
    qty = req->quantity;

    if (req->slave != app_config::kModbusSlaveId) {
        rs485_diag::push_discard(rs485_diag::DiscardReason::WrongSlave, rx_tick, slave, func,
                                 static_cast<uint16_t>(frame_len));
        return;
    }
    if (g_server == nullptr) {
        rs485_diag::push_discard(rs485_diag::DiscardReason::NotForUs, rx_tick, slave, func,
                                 static_cast<uint16_t>(frame_len));
        return;
    }

    panel::wb_master_activity_note(rx_end_us);
    std::vector<uint8_t> out;
    uint8_t ex = 0;
    const auto res = g_server->process(app_config::kModbusSlaveId, *req, out, ex);
    if (res == panel::ModbusProcessResult::NotForUs) {
        rs485_diag::push_discard(rs485_diag::DiscardReason::NotForUs, rx_tick, slave, func,
                                 static_cast<uint16_t>(frame_len));
        return;
    }

    uint16_t flags = kFlagCrcOk;
    uint32_t rx_to_tx = 0;
    if (res == panel::ModbusProcessResult::Exception) {
        flags |= kFlagException;
    }
    if (!out.empty()) {
        flags |= kFlagTxAttempted;
        const int64_t tx_start = diag_now_us();
        const int nbytes = board::uart_write(out.data(), static_cast<int>(out.size()));
        rx_to_tx = static_cast<uint32_t>(tx_start - rx_end_us);
        if (nbytes > 0) {
            flags |= kFlagTxOk;
        }
    }
    rs485_diag::push_frame(rx_tick, slave, func, start_reg, qty, static_cast<uint16_t>(frame_len),
                           flags, ex, rx_to_tx);
}
#endif

void process_rx_bytes(std::vector<uint8_t>& acc, const uint8_t* data, size_t len) {
    int64_t frame_start_us = 0;
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    if (acc.empty() && len > 0) {
        frame_start_us = esp_timer_get_time();
    } else if (!acc.empty()) {
        frame_start_us = 0; // continue existing frame; start marked when acc was empty before this batch
    }
#endif

    for (size_t i = 0; i < len; ++i) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        if (acc.empty()) {
            frame_start_us = esp_timer_get_time();
        }
#endif
        acc.push_back(data[i]);
        size_t need = complete_frame_len(acc);
        if (need != 0 && acc.size() >= need && !panel::modbus_verify_crc(acc.data(), need)) {
            need = 0;
        }
        if (need == 0 || acc.size() < need) {
            if (need == 0 && acc.size() > 8) {
                acc.erase(acc.begin());
            }
            continue;
        }
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        if (frame_start_us != 0) {
            latency_diag::record_us(latency_diag::Metric::FrameToComplete,
                                    esp_timer_get_time() - frame_start_us);
        }
#endif
#if APP_RS485_DIAG_ENABLED
        const int64_t rx_end_us = diag_now_us();
        handle_complete_frame(acc.data(), need, rx_end_us);
#else
        if (panel::modbus_verify_crc(acc.data(), need)) {
            process_frame_core(acc.data(), need, nullptr);
        }
#endif
        acc.erase(acc.begin(), acc.begin() + static_cast<std::ptrdiff_t>(need));
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        frame_start_us = 0;
#endif
    }

    if (acc.size() > 256) {
#if APP_RS485_DIAG_ENABLED
        rs485_diag::inc_acc_overflow();
        rs485_diag::push_discard(rs485_diag::DiscardReason::AccOverflow, diag_tick_ms(), 0, 0,
                                 static_cast<uint16_t>(acc.size()));
#endif
        acc.clear();
    }
}

void uart_task_poll(void*) {
    std::vector<uint8_t> acc;
    acc.reserve(256);
    uint8_t chunk[128];
    for (;;) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        board::uart_consume_events();
#endif
        const int64_t read_start_us = esp_timer_get_time();
        const int n = board::uart_read(chunk, sizeof(chunk), 50);
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::record_us(latency_diag::Metric::UartRead, esp_timer_get_time() - read_start_us);
        if (n <= 0) {
            latency_diag::inc_uart_read_zero_waits_50ms();
        }
#endif
        if (n > 0) {
            process_rx_bytes(acc, chunk, static_cast<size_t>(n));
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
void uart_drain_hw_buffer(std::vector<uint8_t>& acc, uint8_t* chunk, const size_t chunk_size) {
    for (;;) {
        const size_t pending = board::uart_rx_buffered_len();
        const size_t want =
            std::min(pending > 0 ? pending : chunk_size, chunk_size);
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        const int64_t read_start_us = esp_timer_get_time();
#endif
        const int n = board::uart_read_available(chunk, static_cast<int>(want));
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        if (n > 0) {
            latency_diag::record_us(latency_diag::Metric::UartRead,
                                    esp_timer_get_time() - read_start_us);
        }
#endif
        if (n <= 0) {
            break;
        }
        process_rx_bytes(acc, chunk, static_cast<size_t>(n));
    }
}

void uart_task_event(void*) {
    std::vector<uint8_t> acc;
    acc.reserve(256);
    uint8_t chunk[256];
    constexpr TickType_t kEventWaitTicks = pdMS_TO_TICKS(5);

    for (;;) {
        uart_event_t ev{};
        const bool woke = board::uart_wait_event(&ev, kEventWaitTicks);
        if (woke) {
            do {
                if (ev.type != UART_DATA) {
                    board::uart_drain_hw_errors(ev);
                }
                if (ev.type == UART_FIFO_OVF || ev.type == UART_BUFFER_FULL) {
                    uint8_t discard[256];
                    while (board::uart_read_available(discard, sizeof(discard)) > 0) {
                    }
                }
            } while (board::uart_wait_event(&ev, 0));
        }
        // Event wakeup or 5 ms timeout: always sweep HW RX (covers missed UART_DATA).
        uart_drain_hw_buffer(acc, chunk, sizeof(chunk));
    }
}
#endif

} // namespace

namespace modbus_task {

void start(panel::ButtonModel& model) {
    static panel::ModbusRegisterServer server(model);
    static panel::FastModbusEngine fast(model, app_config::kFastModbusServerId);
    g_model = &model;
    g_server = &server;
    g_fast = &fast;
    panel::modbus_register_set_enabled_hook(on_enabled_changed);

#if APP_RS485_DIAG_ENABLED
    rs485_diag::register_modbus_hooks();
    rs485_diag::start();
#endif

    const auto restart = fast.build_restart_event_frame();
    board::uart_write(restart.data(), static_cast<int>(restart.size()));

#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
    board::uart_configure_rx_tuning();
    xTaskCreatePinnedToCore(uart_task_event, "modbus_uart", 8192, nullptr, 5, nullptr, 0);
#else
    xTaskCreatePinnedToCore(uart_task_poll, "modbus_uart", 8192, nullptr, 5, nullptr, 0);
#endif
}

void notify_button_press(size_t index, uint16_t counter) {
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

void notify_discrete_input(size_t index) {
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    const int64_t t0 = esp_timer_get_time();
#endif
    notify_discrete_for_button(index);
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
    latency_diag::record_us(latency_diag::Metric::FastNotify, esp_timer_get_time() - t0);
    if (g_fast != nullptr) {
        const size_t depth =
            g_fast->queue_depth() + (g_fast->in_flight_active() ? static_cast<size_t>(1) : 0);
        latency_diag::note_fast_queue_depth(depth);
    }
#endif
}

} // namespace modbus_task