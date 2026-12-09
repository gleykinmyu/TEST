#pragma once

#include "mb/register_access.h"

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
    void notify_ui();

    static Modbus& instance();

private:
    friend bool esp_mb_begin_request();
    friend void esp_mb_note_result(bool ok);

    static void diag_timer_cb(void* arg);

    Config config_{};
    void* slave_{nullptr};
    RegisterAccess access_{};
    std::atomic<TaskHandle_t> ui_task_{nullptr};
    std::atomic<uint32_t> reg_ok_count_{0};
    std::atomic<uint32_t> reg_err_count_{0};
    ::esp_timer* diag_timer_{nullptr};
    bool add_failed_{false};
    bool started_{false};
};

} // namespace panel