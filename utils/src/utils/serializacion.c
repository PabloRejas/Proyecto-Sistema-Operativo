#include "serializacion.h"

void buffer_create(Buffer *buffer, uint32_t size) {
    buffer->bytes = malloc(size + sizeof(buffer->size));
    if (!buffer->bytes) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }

    assert(sizeof(uint32_t) == sizeof(buffer->size));
    assert(sizeof(uint32_t) == INICIO_BUFFER);

    // Al principio del buffer se guarda el tamaño del resto del buffer
    *((uint32_t*)buffer->bytes) = size;

    buffer->offset = INICIO_BUFFER;
    buffer->size = size;
}

void buffer_destroy(Buffer *buffer) {
    free(buffer->bytes);
}


void buffer_add(Buffer *restrict buffer, const void *restrict bytes, uint32_t size) {
    memcpy(buffer->bytes + buffer->offset, bytes, size);
    buffer->offset += size;
}

void buffer_read(Buffer *restrict buffer, void *restrict bytes, uint32_t size) {
    memcpy(bytes, buffer->bytes + buffer->offset, size);
    buffer->offset += size;
}


void buffer_add_string(Buffer *buffer, uint32_t length, const char *string) {
    buffer_add(buffer, &length, sizeof(length));
    buffer_add(buffer, string,  length);
}

char *buffer_read_string(Buffer *restrict buffer, uint32_t *restrict length) {
    buffer_read(buffer, length, sizeof(*length));

    // +1 para reservar el '\0'
    char *string = malloc(*length+1);
    if (!string) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }
    buffer_read(buffer, string, *length);

    // No confío en el emisor y le agrego el '\0' yo mismo :P
    string[*length] = '\0';

    return string;
}


void buffer_add_uint32(Buffer *buffer, uint32_t data) {
    buffer_add(buffer, &data, sizeof(data));
}

uint32_t buffer_read_uint32(Buffer *buffer) {
    uint32_t data;
    buffer_read(buffer, &data, sizeof(data));
    return data;
}


void buffer_add_uint8(Buffer *buffer, uint8_t data) {
    buffer_add(buffer, &data, sizeof(data));
}

uint8_t buffer_read_uint8(Buffer *buffer) {
    uint8_t data;
    buffer_read(buffer, &data, sizeof(data));
    return data;
}
