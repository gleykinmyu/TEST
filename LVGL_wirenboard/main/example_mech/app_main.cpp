#include "app_config.h"
#include "mech_model.h"
#include "ui/mech_screen.h"

#include "board_driver.hpp"
#include "mb/modbus.hpp"
#include "ui/ui_task.h"

#include "esp_log.h"
#include "esp_random.h"

static const char* TAG = "app_mech";

extern "C" void app_main(void) {
    ESP_LOGI(TAG, "LVGL Wiren Board mechanism panel");

    static panel::MechModel model;
    model.init(static_cast<uint32_t>(esp_random()));

    ESP_ERROR_CHECK(board::display_init());

    const panel::Modbus::Config mb_cfg{
        app_config::kModbusSlaveId,
        board::kRs485Uart,
        app_config::kUartBaud,
        app_config::kUartDataBits,
        app_config::kUartParity,
        app_config::kUartStopBits,
        board::kRs485TxGpio,
        board::kRs485RxGpio,
    };
    static panel::Modbus modbus{mb_cfg};
    if (!model.register_mb(modbus)) {
        ESP_LOGE(TAG, "MechModel::register_mb failed");
        abort();
    }
    if (modbus.start() != ESP_OK) {
        ESP_LOGE(TAG, "Modbus::start failed");
        abort();
    }

    static ui::MechScreen screen{model};
    ui::ui_task_start(screen, modbus);
}