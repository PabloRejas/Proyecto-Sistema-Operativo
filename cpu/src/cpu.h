#ifndef CPU_LOG_H_
#define CPU_LOG_H_

#include <utils/base.h>


typedef struct {

    uint32_t pc;
    union {
        uint8_t ax;
        uint32_t eax;
    };
    union {
        uint8_t bx;
        uint32_t ebx;
    };
    union {
        uint8_t cx;
        uint32_t ecx;
    };
    union {
        uint8_t dx;
        uint32_t edx;
    };
    uint32_t si, di;

} Registros;


typedef struct {
    uint32_t id;
    Registros reg;
    t_config *conf;
    int sock_kernel_scheduler;
} CPU;

#endif
