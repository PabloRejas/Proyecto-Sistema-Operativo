#pragma once
#include "base.h"

typedef struct {
    // Acá se guarda la data.
    // Se accede con las funciones de buffer_agregar y buffer_leer y no directamente
    void *stream;

    // Posición actual del buffer. Inicia en 0
    uint32_t offset;

    // Tamaño de la reserva de memoria del stream
    uint32_t size;
} Buffer;
//~~~~~~~~~~~~~ Funciones básicas de Buffer ~~~~~~~~~~~~~~~~~~~~~~~~~

/* Crea un buffer vacío con offset=0.
 *
 * Prácticamente es lo mismo que crearlo así: Buffer buffer = {};
 *
 * Si no le agregamos nada (con buffer_agregar_***), no hace falta destruirlo
 * pero se puede hacer igual
 */
void crear_buffer(Buffer *buffer);

/* Libera el stream asociado al buffer.
 *
 * OJO: No libera las strings deserializadas con buffer_leer_string.
 *      Esas se liberan con free() manualmente.
 */
void destruir_buffer(Buffer *buffer);

//~~~~~~~~~~~~~~~~~~~~Funciones de lectura/escritura general ~~~~~~~~~~~~~~~~~~~~~


// Agrega un stream de datos al buffer en la posición actual y avanza el offset
void buffer_agregar(Buffer *buffer, const void *data, uint32_t size);

// Copia los bytes al puntero *data desde el buffer y avanza el offset.
void buffer_leer(Buffer *buffer, void *data, uint32_t size);

//~~~~~~~~Funciones de lectura/escritura para cada tipo de datos ~~~~~~~~~~~~~~~~~~~~~~~~~~~

// Escribe un string en el buffer y avanza el offset según su longitud.
void buffer_agregar_string(Buffer *buffer, const char *string);

/* Lee un string del buffer y avanza el offset según su longitud.
 *
 * Retorna el string obtenido que debe liberarse con free()
 */
char *buffer_leer_string(Buffer *buffer);

// Escribe un uint32 en el buffer y avanza el offset
void buffer_agregar_uint32(Buffer *buffer, uint32_t data);

// Lee un uint32_t del buffer y avanza el offset
uint32_t buffer_leer_uint32(Buffer *buffer);


// Escribe un uint8_t en el buffer y avanza el offset
void buffer_agregar_uint8(Buffer *buffer, uint8_t data);

// Lee un uint8_t del buffer y avanza el offset
uint8_t buffer_leer_uint8(Buffer *buffer);
