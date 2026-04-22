#pragma once
#include "base.h"

#define INICIO_BUFFER ( sizeof(uint32_t) )
#define buffer_string_size(string) ( sizeof(uint32_t) + strlen(string) )

typedef struct {
    void *bytes;
    uint32_t offset;
    uint32_t size;
} Buffer;

/* Funciones básicas de Buffer */

// Crea un buffer vacío de tamaño size y offset=INICIO_BUFFER
void buffer_create(Buffer *buffer, uint32_t size);

// Libera la memoria asociada al buffer
void buffer_destroy(Buffer *buffer);

// Agrega un stream al buffer en la posición actual (copia los datos) y avanza el offset (desplazamiento)
void buffer_add(Buffer *buffer, const void *bytes, uint32_t size);

// Copia los datos al puntero *bytes desde el buffer y avanza el offset.
void buffer_read(Buffer *buffer, void *bytes, uint32_t size);


/* Funciones de Buffer para cada tipo de datos */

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
