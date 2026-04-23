#pragma once
#include "base.h"

/* Calcular el tamaño de un string dentro de un buffer. Los primeros 32 bits
 * representan el tamaño del string y sirven para que el receptor sepa cuántos
 * bytes tiene que copiar al deserializar.
 */
#define buffer_string_size(string) ( sizeof(uint32_t) + strlen(string) )

typedef struct {
    // Acá se guarda la data.
    // Se accede con las funciones de buffer_add y buffer_read y no directamente
    void *stream;

    // Posición actual del buffer. Inicia en 0
    uint32_t offset;

    // Tamaño de la reserva de memoria del stream
    uint32_t size;
} Buffer;


/* Funciones básicas de Buffer */


// Crea un buffer vacío de tamaño size y offset=0
void buffer_create(Buffer *buffer, uint32_t size);

/* Libera la memoria asociada al buffer.
 *
 * OJO: no libera las strings deserializadas con buffer_read_string
 */
void buffer_destroy(Buffer *buffer);


/* Funciones de lectura/escritura general */


// Agrega un stream al buffer en la posición actual (copia los datos) y avanza el offset (desplazamiento)
void buffer_add(Buffer *buffer, const void *data, uint32_t size);

// Copia los bytes al puntero *data desde el buffer y avanza el offset.
void buffer_read(Buffer *buffer, void *data, uint32_t size);


/* Funciones de lectura/escritura para cada tipo de datos */


// Agrega string al buffer con un uint32_t adelante indicando su longitud
void buffer_add_string(Buffer *buffer, uint32_t length, const char *string);

// Lee un string y su longitud del buffer y avanza el offset.
//
// Retorna el string obtenido que debe liberarse con free()
char *buffer_read_string(Buffer *buffer, uint32_t *length);


// Agrega un uint32_t al buffer
void buffer_add_uint32(Buffer *buffer, uint32_t data);

// Lee un uint32_t del buffer y avanza el offset
uint32_t buffer_read_uint32(Buffer *buffer);


// Agrega un uint8_t al buffer
void buffer_add_uint8(Buffer *buffer, uint8_t data);

// Lee un uint8_t del buffer y avanza el offset
uint8_t buffer_read_uint8(Buffer *buffer);
