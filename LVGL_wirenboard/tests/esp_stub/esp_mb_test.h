#pragma once

#include "mb_types.h"

void esp_stub_set_broadcast(bool broadcast);
void esp_stub_reset_counters();
unsigned esp_stub_ok_count();
unsigned esp_stub_err_count();

#ifdef __cplusplus
extern "C" {
#endif

mb_err_enum_t mbc_reg_holding_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                       uint16_t n_regs, mb_reg_mode_enum_t mode);
mb_err_enum_t mbc_reg_input_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                     uint16_t n_regs);
mb_err_enum_t mbc_reg_discrete_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                        uint16_t n_discrete);
mb_err_enum_t mbc_reg_coils_slave_cb(mb_base_t* inst, uint8_t* reg_buffer, uint16_t address,
                                     uint16_t n_coils, mb_reg_mode_enum_t mode);

#ifdef __cplusplus
}
#endif