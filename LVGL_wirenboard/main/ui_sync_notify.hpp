#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void ui_sync_notify_register_task(TaskHandle_t task);
extern "C" void ui_sync_notify_generation_changed();