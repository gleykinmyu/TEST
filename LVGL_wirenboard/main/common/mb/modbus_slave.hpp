#pragma once

#include "mb/register_map.h"

#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace modbus_slave {

struct SlaveConfig {
    uint8_t slave_id;
    uart_port_t port;
    uint32_t baud;
    uart_word_length_t data_bits;
    uart_parity_t parity;
    uart_stop_bits_t stop_bits;
    int tx_gpio;
    int rx_gpio;
};

void start(const SlaveConfig& config, const panel::RegisterMap& map);
void set_ui_task(TaskHandle_t task);
void notify_ui();

} // namespace modbus_slave