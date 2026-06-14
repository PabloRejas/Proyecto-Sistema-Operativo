#include "registros.h"

char *registros_a_string(const Registros *registros) {
    return
        string_from_format("PC: %X EAX: %X EBX: %X ECX: %X EDX: %X SI: %X DI: %X",
              registros->pc,
              registros->eax,
              registros->ebx,
              registros->ecx,
              registros->edx,
              registros->si,
              registros->di);
}

void log_registros(const Registros *registros) {
    char *string = registros_a_string(registros);
    log_debug(logger, "%s", string);
    free(string);
}

void buffer_agregar_registros(Buffer *buffer, const Registros *registros) {

    buffer_agregar_uint32(buffer, registros->pc);

    // Los registros de 8 bits entran en los extendidos gracias al union
    buffer_agregar_uint32(buffer, registros->eax);
    buffer_agregar_uint32(buffer, registros->ebx);
    buffer_agregar_uint32(buffer, registros->ecx);
    buffer_agregar_uint32(buffer, registros->edx);

    buffer_agregar_uint32(buffer, registros->si);
    buffer_agregar_uint32(buffer, registros->di);
}

void buffer_leer_registros(Buffer *buffer, Registros *restrict registros) {

    registros->pc = buffer_leer_uint32(buffer);

    // Los registros de 8 bits entran en los extendidos gracias al union
    registros->eax = buffer_leer_uint32(buffer);
    registros->ebx = buffer_leer_uint32(buffer);
    registros->ecx = buffer_leer_uint32(buffer);
    registros->edx = buffer_leer_uint32(buffer);

    registros->si = buffer_leer_uint32(buffer);
    registros->di = buffer_leer_uint32(buffer);
}
