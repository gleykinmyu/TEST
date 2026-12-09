#include "mb/reg_lock.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace panel {

namespace {

SemaphoreHandle_t reg_mutex() {
    static StaticSemaphore_t storage;
    static SemaphoreHandle_t mtx = xSemaphoreCreateMutexStatic(&storage);
    return mtx;
}

} // namespace

void reg_lock() {
    xSemaphoreTake(reg_mutex(), portMAX_DELAY);
}

void reg_unlock() {
    xSemaphoreGive(reg_mutex());
}

} // namespace panel