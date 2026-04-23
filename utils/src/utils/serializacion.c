#include "serializacion.h"

void buffer_create(Buffer *buffer, uint32_t size) {
    buffer->stream = malloc(size);
    if (!buffer->stream) {
        log_perror(__FUNCTION__, "malloc");
        abort();
    }

    buffer->offset = 0;
    buffer->size = size;
}

void buffer_destroy(Buffer *buffer) {
    free(buffer->stream);
}


void buffer_add(Buffer *restrict buffer, const void *restrict data, uint32_t size) {
    memcpy(buffer->stream + buffer->offset, data, size);
    buffer->offset += size;
}

void buffer_read(Buffer *restrict buffer, void *restrict data, uint32_t size) {
    memcpy(data, buffer->stream + buffer->offset, size);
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
