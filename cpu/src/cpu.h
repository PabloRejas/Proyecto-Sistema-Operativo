#ifndef CPU_LOG_H_
#define CPU_LOG_H_

#include <utils/base.h>
#include <utils/conexion.h>


/* esta estructura la puse en el utils/base.h asi que no hace falta que este aqui, pero igual lo dejo comentado xd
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
*/

typedef struct {
    uint32_t identificador;
    Registros registros;
    t_config *config;
    int socket_kernel_scheduler,
        socket_kernel_memory,
        *sockets_memory_stick; // Un array dinámico? Una estructura de servidor
                               // multihilo como la que hice en mi tp anterior?
} CPU;

#endif
