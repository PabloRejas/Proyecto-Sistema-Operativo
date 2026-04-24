#include "ms_base.h"


void enviar_tamanio_memory_stick(int socket, uint32_t tamanio) {

    Buffer buffer;
    crear_buffer(&buffer);

    // serializa solo el tamaño
    buffer_agregar_uint32(&buffer, tamanio);

    // envio el op code de que quiero enviar el tamaño del Memory Stick

    op_code codigo = OP_RECIBIR_MEMORIA_MEMORY_STICK;
    send(socket, &codigo, sizeof(op_code), 0);

    // luego el buffer (ya incluye el tamaño internamente)
    enviar_buffer(socket, &buffer);

    destruir_buffer(&buffer);
}