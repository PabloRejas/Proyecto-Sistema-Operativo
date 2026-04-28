#include "ms_base.h"


void enviar_tamanio_memory_stick(int socket, uint32_t tamanio) {

    Paquete paquete;
    // envio el op code de que quiero enviar el tamaño del Memory Stick
    crear_paquete(&paquete, OP_RECIBIR_MEMORIA_MEMORY_STICK);

    // serializa solo el tamaño
    buffer_agregar_uint32(&paquete.payload, tamanio);

    // luego el buffer (ya incluye el tamaño internamente)
    enviar_paquete(socket, &paquete);

    liberar_paquete(&paquete);
}
