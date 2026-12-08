#include "board_driver.hpp"

#include "app_config.h"
#include "latency_diag.hpp"
#include "rs485_diag.hpp"

#include <algorithm>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

#if BSP_STUB
#include "bsp/esp-bsp.h"
#else
#include <cassert>

#include "esp_lcd_touch.h"
#include "esp_lv_adapter.h"
#include "display_diag.hpp"
#include "esp_lcd_panel_rgb.h"
#include "fb_trace.h"
#include "waveshare_rgb_lcd_port.h"
#endif

namespace board {

static const char* TAG = "board";

#if !BSP_STUB
static esp_lcd_touch_handle_t s_touch_handle = nullptr;
#endif

static QueueHandle_t s_uart_queue = nullptr;

static void uart_note_hw_error(const uart_event_type_t type) {
    switch (type) {
    case UART_FIFO_OVF:
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::inc_uart_hw_fifo_ovf();
#endif
        if (app_config::kRs485DiagEnabled) {
            rs485_diag::inc_uart_fifo_ovf();
        }
        break;
    case UART_BUFFER_FULL:
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::inc_uart_buffer_full();
#endif
        if (app_config::kRs485DiagEnabled) {
            rs485_diag::inc_uart_buffer_full();
        }
        break;
    case UART_FRAME_ERR:
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::inc_uart_frame_err();
#endif
        if (app_config::kRs485DiagEnabled) {
            rs485_diag::inc_uart_frame_err();
        }
        break;
    case UART_PARITY_ERR:
#if defined(APP_LATENCY_DIAG) && APP_LATENCY_DIAG
        latency_diag::inc_uart_parity_err();
#endif
        if (app_config::kRs485DiagEnabled) {
            rs485_diag::inc_uart_parity_err();
        }
        break;
    default:
        break;
    }
}

esp_err_t uart_rs485_init() {
    const uart_config_t cfg = {
        .baud_rate = static_cast<int>(app_config::kUartBaud),
        .data_bits = app_config::kUartDataBits,
        .parity = app_config::kUartParity,
        .stop_bits = app_config::kUartStopBits,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .rx_flow_ctrl_thresh = 0,
        .source_clk = UART_SCLK_DEFAULT,
    };
#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
    constexpr int kUartDriverRxBuf = 1024;
    constexpr int kUartDriverTxBuf = 512;
#else
    constexpr int kUartDriverRxBuf = 512;
    constexpr int kUartDriverTxBuf = 512;
#endif
    ESP_RETURN_ON_ERROR(
        uart_driver_install(app_config::kUartPort, kUartDriverRxBuf, kUartDriverTxBuf, 20,
                            &s_uart_queue, 0),
        TAG, "uart install");
    ESP_RETURN_ON_ERROR(uart_param_config(app_config::kUartPort, &cfg), TAG, "uart config");
    // uart_set_pin: (port, TX, RX, RTS, CTS) — matches Waveshare 02_RS485_Test (16/15), no DE pin.
    ESP_RETURN_ON_ERROR(
        uart_set_pin(app_config::kUartPort, app_config::kUartTxGpio, app_config::kUartRxGpio,
                     UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE),
        TAG, "uart pins");
    ESP_LOGI(TAG, "UART%d RS-485 %lu 8N2 TX=%d RX=%d slave=%u",
             static_cast<int>(app_config::kUartPort),
             static_cast<unsigned long>(app_config::kUartBaud), app_config::kUartTxGpio,
             app_config::kUartRxGpio, app_config::kModbusSlaveId);
#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
    uart_event_init_rx();
    ESP_LOGI(TAG, "UART event RX mode, rx_timeout=3 always_timeout=1");
#endif
    return ESP_OK;
}

void uart_consume_events() {
#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
    // modbus_uart_task owns UART_DATA; dequeuing here drops events without reading RX.
    return;
#endif
    if (s_uart_queue == nullptr) {
        return;
    }
    uart_event_t event{};
    while (xQueueReceive(s_uart_queue, &event, 0) == pdTRUE) {
        if (event.type != UART_DATA) {
            uart_note_hw_error(event.type);
        } else {
            uint8_t discard[256];
            while (uart_read(discard, sizeof(discard), 0) > 0) {
            }
        }
    }
}

#if defined(APP_MODBUS_UART_EVENT) && APP_MODBUS_UART_EVENT
bool uart_wait_event(uart_event_t* ev, const TickType_t wait) {
    if (s_uart_queue == nullptr || ev == nullptr) {
        return false;
    }
    return xQueueReceive(s_uart_queue, ev, wait) == pdTRUE;
}

void uart_drain_hw_errors(const uart_event_t& event) {
    uart_note_hw_error(event.type);
}

int uart_read_available(uint8_t* buf, const int max_len) {
    return ::uart_read_bytes(app_config::kUartPort, buf, max_len, 0);
}

size_t uart_rx_buffered_len() {
    size_t len = 0;
    if (::uart_get_buffered_data_len(app_config::kUartPort, &len) != ESP_OK) {
        return 0;
    }
    return len;
}

void uart_flush_rx() {
    (void)::uart_flush_input(app_config::kUartPort);
}

void uart_event_recover_rx() {
    (void)::uart_flush_input(app_config::kUartPort);
    if (s_uart_queue != nullptr) {
        xQueueReset(s_uart_queue);
    }
}

void uart_event_init_rx() {
    uart_configure_rx_tuning();
    (void)uart_set_always_rx_timeout(app_config::kUartPort, true);
    uart_event_recover_rx();
}

void uart_read_event_chunk(uint8_t* buf, const size_t want, size_t* out_read) {
    size_t got = 0;
    if (out_read != nullptr) {
        *out_read = 0;
    }
    if (buf == nullptr || want == 0) {
        return;
    }
    const int n =
        ::uart_read_bytes(app_config::kUartPort, buf, want, portMAX_DELAY);
    got = n > 0 ? static_cast<size_t>(n) : 0;
    if (out_read != nullptr) {
        *out_read = got;
    }
    if (got < want) {
        ESP_LOGW(TAG, "uart_read_event_chunk: wanted %u got %u", static_cast<unsigned>(want),
                 static_cast<unsigned>(got));
    }
}

void uart_configure_rx_tuning() {
    // Wake on first byte; inter-byte gap ~T3.5 @ 8N2 (~3.5 char times; MB_SERIAL_TOUT=3).
    (void)uart_set_rx_full_threshold(app_config::kUartPort, 1);
    (void)uart_set_rx_timeout(app_config::kUartPort, 3);
}
#endif

int uart_read(uint8_t* buf, const int max_len, const int timeout_ms) {
    return ::uart_read_bytes(app_config::kUartPort, buf, max_len, pdMS_TO_TICKS(timeout_ms));
}

int uart_write(const uint8_t* buf, const int len) {
    return ::uart_write_bytes(app_config::kUartPort, reinterpret_cast<const char*>(buf), len);
}

void touch_diag_poll() {
#if !BSP_STUB
    if (!app_config::kRs485DiagEnabled || s_touch_handle == nullptr) {
        return;
    }
    if (esp_lcd_touch_read_data(s_touch_handle) != ESP_OK) {
        rs485_diag::inc_gt911_read_err();
    }
#endif
}

esp_err_t display_init() {
#if BSP_STUB
    ESP_RETURN_ON_ERROR(bsp_display_start(), TAG, "bsp display");
    bsp_display_backlight_on();
    return ESP_OK;
#else
    const esp_lv_adapter_rotation_t rotation = ESP_LV_ADAPTER_ROTATE_0;
    // DEFAULT_RGB → TRIPLE_PARTIAL (Espressif). Do not use DOUBLE_FULL/DIRECT from ui task:
    // flush waits on the LVGL worker task notification; lv_refr_now() from lvgl_ui_task deadlocks.
    const esp_lv_adapter_tear_avoid_mode_t tear_mode = ESP_LV_ADAPTER_TEAR_AVOID_MODE_DEFAULT_RGB;

    esp_lcd_panel_handle_t panel_handle = nullptr;
    esp_lcd_touch_handle_t touch_handle = nullptr;

    ESP_RETURN_ON_ERROR(
        waveshare_esp32_s3_rgb_lcd_init(tear_mode, rotation, &panel_handle, &touch_handle), TAG,
        "waveshare lcd");
    s_touch_handle = touch_handle;
    ESP_RETURN_ON_ERROR(waveshare_rgb_lcd_backlight_on(), TAG, "backlight");

    esp_lv_adapter_config_t adapter_config = ESP_LV_ADAPTER_DEFAULT_CONFIG();
    adapter_config.task_stack_size = 12 * 1024;
    adapter_config.stack_in_psram = true;
    adapter_config.task_core_id = 1;
    ESP_RETURN_ON_ERROR(esp_lv_adapter_init(&adapter_config), TAG, "lv adapter init");

    esp_lv_adapter_display_config_t disp_config = ESP_LV_ADAPTER_DISPLAY_RGB_DEFAULT_CONFIG(
        panel_handle, nullptr, EXAMPLE_LCD_H_RES, EXAMPLE_LCD_V_RES, rotation);
    disp_config.tear_avoid_mode = tear_mode;
    disp_config.profile.use_psram = true;

    lv_display_t* disp = esp_lv_adapter_register_display(&disp_config);
    assert(disp != nullptr);

    if (touch_handle != nullptr) {
        esp_lv_adapter_touch_config_t touch_config =
            ESP_LV_ADAPTER_TOUCH_DEFAULT_CONFIG(disp, touch_handle);
        lv_indev_t* touch = esp_lv_adapter_register_touch(&touch_config);
        assert(touch != nullptr);
    }

    ESP_RETURN_ON_ERROR(esp_lv_adapter_start(), TAG, "lv adapter start");

    void* rgb_fb0 = nullptr;
    void* rgb_fb1 = nullptr;
    void* rgb_fb2 = nullptr;
    if (esp_lcd_rgb_panel_get_frame_buffer(panel_handle, 3, &rgb_fb0, &rgb_fb1, &rgb_fb2) == ESP_OK) {
        fb_trace_register_panel_fbs(rgb_fb0, rgb_fb1, rgb_fb2);
    }

#if defined(APP_DISPLAY_DIAG) && APP_DISPLAY_DIAG
    // повторный register_event_callbacks заменяет on_frame_buf_complete адаптера.
    display_diag::attach_lvgl_display(disp);
    ESP_LOGI(TAG, "display diag: LV_EVENT_REFR_READY hook");
#endif

    ESP_LOGI(TAG, "Waveshare RGB LCD + esp_lv_adapter ready PCLK=%d Hz bounce_px=%d",
             EXAMPLE_LCD_PIXEL_CLOCK_HZ, EXAMPLE_RGB_BOUNCE_BUFFER_SIZE_PX);
    return ESP_OK;
#endif
}

} // namespace board