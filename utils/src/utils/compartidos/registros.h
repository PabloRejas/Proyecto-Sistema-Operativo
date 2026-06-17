#pragma once
#include <utils/base.h>
#include <utils/serializacion.h>

// Estructura de registros de un Proceso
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

// Genera un string que informa el contenido de los registros en decimal.
// Debe liberarse con free().
char *registros_a_string(const Registros *registros);

// Muestra en los logs el contenido de los registros
void log_registros(const Registros *registros);

// Serializar registros en un Buffer
void buffer_agregar_registros(Buffer *buffer, const Registros *registros);

// Deserializar registros de un Buffer
void buffer_leer_registros(Buffer *buffer, Registros *registros);
