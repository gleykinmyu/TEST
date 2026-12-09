#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct mb_base_t mb_base_t;

typedef enum {
    MB_ENOERR,
    MB_ENOREG,
    MB_EINVAL,
    MB_EPORTERR,
    MB_ENORES,
    MB_EIO,
    MB_EILLSTATE,
    MB_ERECVDATA,
    MB_ETIMEDOUT,
    MB_EILLFUNC,
    MB_EBUSY,
    MB_ENOCONN,
} mb_err_enum_t;

typedef enum {
    MB_REG_READ = 0x0001,
    MB_REG_WRITE = 0x0002,
} mb_reg_mode_enum_t;

#ifdef __cplusplus
}
#endif