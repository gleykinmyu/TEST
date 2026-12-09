#pragma once

#include "mb/mb_areas.h"

#include "driver/uart.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <atomic>
#include <cstddef>

struct esp_timer;

namespace panel {

class Modbus {
public:
    struct Config {
        uint8_t slave_id;
        uart_port_t port;
        uint32_t baud;
        uart_word_length_t data_bits;
        uart_parity_t parity;
        uart_stop_bits_t stop_bits;
        int tx_gpio;
        int rx_gpio;
    };

    explicit Modbus(const Config& cfg);
    Modbus(const Modbus&) = delete;
    Modbus& operator=(const Modbus&) = delete;

    bool add_areas(const AreaSpec* specs, size_t n);
    esp_err_t start();
    void set_ui_task(TaskHandle_t task);
    void lock();
    void unlock();

    static Modbus& instance();

private:
    friend struct StdFcGate;

    void poll_slave_events();

    bool request_prologue(uint8_t& uid);
    void note_handler_result(int ex);
    int wrap_handler(size_t std_fc_index, void* inst, uint8_t* pdu, uint16_t* len);
    void install_fc_wrapper(uint8_t fc, size_t std_fc_index);
    void notify_ui();

    static void mb_event_task(void* arg);
    static void diag_timer_cb(void* arg);

    Config config_{};
    void* slave_{nullptr};
    AreaTable areas_{};
    std::atomic<TaskHandle_t> ui_task_{nullptr};
    std::atomic<uint32_t> response_count_{0};
    std::atomic<uint32_t> exception_count_{0};
    ::esp_timer* diag_timer_{nullptr};
    bool add_failed_{false};
    bool any_areas_{false};
    bool started_{false};
};

} // namespace panel
